import { SiConverter } from '../../../../../tools/src/convert.ts';
import {
	LogDecoder,
	LogFormatError,
	type LogHeader,
	olderVersionNote,
	type Stream
} from '../../../../../tools/src/decoder.ts';
import { enumLabel } from '../../../../../tools/src/format.ts';
import { type AltitudePoint, findLiftoffUs, smoothAltitude } from './flightAltitude.ts';
import { type AttitudePoint, integrateAttitude } from './flightAttitude.ts';
import type { SensorSample } from './flightTimeline.ts';

const LAUNCH_STATE = 'IN_FLIGHT';

/** All the samples of one sensor, in order */
export type SensorTrack = {
	stream: Stream;
	samples: Array<SensorSample>;
};

/** One entry into a state of the flight */
export type FlightTransition = {
	timeUs: number;
	stateIndex: number;
	label: string;
	reason: string;
};

/** A state of the flight and when the log first entered it */
export type FlightStage = {
	label: string;
	enteredUs?: number;
	reason?: string;
};

/** A whole flight rebuilt from its log */
export type Flight = {
	header: LogHeader;
	startUs: number;
	endUs: number;
	stages: Array<FlightStage>;
	transitions: Array<FlightTransition>;
	/** The state before the first transition */
	initialStateIndex: number;
	sensors: Array<SensorTrack>;
	attitudePoints: Array<AttitudePoint>;
	altitudePoints: Array<AltitudePoint>;
	maxAltitudeM: number;
	discardedBytes: number;
	incompleteTailBytes: number;
};

/**
 * Rebuilds a flight from the bytes of its whole log.
 *
 * Throws `LogFormatError` if the file is not a log that can be read, or it has no records.
 */
export function reconstructFlight(bytes: Uint8Array): Flight {
	const decoder = new LogDecoder();
	const records = decoder.push(bytes);
	decoder.finish();

	const header = decoder.header as LogHeader;
	if (records.length === 0) {
		const note = olderVersionNote(header.formatVersion);

		throw new LogFormatError(`the log has no records${note ? ` (${note})` : ''}`);
	}

	const converter = new SiConverter();
	const samplesByStream = new Map<Stream, Array<SensorSample>>(
		header.streams.map((stream) => [stream, []])
	);
	const transitions: Array<FlightTransition> = [];
	let initialStateIndex = 0;
	let startUs = Infinity;
	let endUs = -Infinity;

	for (const record of records) {
		const { stream, values, tUs } = record;

		samplesByStream
			.get(stream)
			?.push({ timeUs: tUs, rawValues: values, siValues: converter.convert(record) });
		startUs = Math.min(startUs, tUs);
		endUs = Math.max(endUs, tUs);

		if (stream.name !== 'state') continue;

		const stateIndex = values.to ?? 0;
		if (transitions.length === 0) initialStateIndex = values.from ?? 0;

		transitions.push({
			timeUs: tUs,
			stateIndex,
			label: enumLabel(header, stream, 'to', stateIndex) ?? String(stateIndex),
			reason: enumLabel(header, stream, 'reason', values.reason ?? 0) ?? String(values.reason)
		});
	}

	const enums = header.json.enums as Record<string, Array<string>> | undefined;
	const stages: Array<FlightStage> = (enums?.state ?? []).map((label, index) => {
		const entry = transitions.find((transition) => transition.stateIndex === index);

		return { label, enteredUs: entry?.timeUs, reason: entry?.reason };
	});

	const initialStage = stages[initialStateIndex];
	if (initialStage) initialStage.enteredUs ??= startUs;

	const sensors = header.streams.flatMap((stream) =>
		stream.model ? { stream, samples: samplesByStream.get(stream) ?? [] } : []
	);
	const imuSamples =
		sensors.find((track) => track.samples[0]?.siValues.gx_rads !== undefined)?.samples ?? [];
	const barometerSamples =
		sensors.find((track) => track.samples.some(({ siValues }) => siValues.alt_m !== undefined))
			?.samples ?? [];

	const launchUs = transitions.find((transition) => transition.label === LAUNCH_STATE)?.timeUs;
	const liftoffUs = launchUs === undefined ? undefined : findLiftoffUs(barometerSamples, launchUs);
	const attitudePoints = liftoffUs === undefined ? [] : integrateAttitude(imuSamples, liftoffUs);
	const altitudePoints = liftoffUs === undefined ? [] : smoothAltitude(barometerSamples, liftoffUs);

	return {
		header,
		startUs,
		endUs,
		stages,
		transitions,
		initialStateIndex,
		sensors,
		attitudePoints,
		altitudePoints,
		maxAltitudeM: altitudePoints.reduce((highest, point) => Math.max(highest, point.altitudeM), 0),
		discardedBytes: decoder.discardedBytes,
		incompleteTailBytes: decoder.incompleteTailBytes
	};
}
