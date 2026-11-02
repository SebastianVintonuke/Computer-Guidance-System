import type { HandlerButtonIcon } from '$lib/components/button-icon/button-icon.svelte';
import type { HandlerParachuteIcon } from '$lib/components/parachute-icon/parachute-icon.svelte';
import type { HandlerReadingCard, Reading } from '$lib/components/reading-card/reading-card.svelte';
import type { StepperStep } from '$lib/components/stepper/stepper.svelte';
import type { HandlerTimeline } from '$lib/components/timeline/timeline.svelte';
import type { Flight, SensorTrack } from '$lib/utils/flight/flightReconstruction';
import type { SensorSample } from '$lib/utils/flight/flightTimeline';

import { siColumnsFor } from '../../../../tools/src/convert.ts';
import { SUPPORTED_VERSION } from '../../../../tools/src/decoder.ts';
import { latestSample, stateIndexAt } from '../../lib/utils/flight/flightTimeline.ts';
import { formatNumber, formatSeconds } from '../../lib/utils/format.ts';

const SLIDER_STEP_US = 100_000;

/** A sample older than this does not describe the current moment */
const STALE_AFTER_US = 2_000_000;

/** The names of docs/state-machine.md. A state not listed here shows its name in the log */
const STAGE_NAMES: Record<string, string> = {
	POWERED_ON: 'Encendida',
	ARMED: 'Armada',
	IN_FLIGHT: 'En vuelo',
	APOGEE: 'Apogeo',
	STABILIZATION: 'Estabilización',
	DESCENT: 'Descenso',
	WAITING: 'En espera'
};

const STABILIZATION_PARACHUTE = { label: '1', title: 'Paracaídas de estabilización' };
const DESCENT_PARACHUTE = { label: '2', title: 'Paracaídas de descenso' };

/** The parachute that acts in each state. The log records the order to open, not the opening */
const PARACHUTE_BY_STAGE: Record<string, HandlerParachuteIcon> = {
	APOGEE: STABILIZATION_PARACHUTE,
	STABILIZATION: STABILIZATION_PARACHUTE,
	DESCENT: DESCENT_PARACHUTE
};

const SENSOR_NAMES: Record<string, string> = { MPU6050: 'IMU', BMP280: 'Barómetro' };

const SI_COLUMNS: Record<string, { label: string; unit: string; decimals: number }> = {
	ax_ms2: { label: 'Acel. x', unit: 'm/s²', decimals: 2 },
	ay_ms2: { label: 'Acel. y', unit: 'm/s²', decimals: 2 },
	az_ms2: { label: 'Acel. z', unit: 'm/s²', decimals: 2 },
	a_g: { label: 'Acel. total', unit: 'g', decimals: 2 },
	gx_rads: { label: 'Giro x', unit: 'rad/s', decimals: 3 },
	gy_rads: { label: 'Giro y', unit: 'rad/s', decimals: 3 },
	gz_rads: { label: 'Giro z', unit: 'rad/s', decimals: 3 },
	p_pa: { label: 'Presión', unit: 'Pa', decimals: 1 },
	t_c: { label: 'Temperatura', unit: '°C', decimals: 2 },
	alt_m: { label: 'Altura', unit: 'm', decimals: 2 }
};

/** A sensor as the panel lists it: the id keeps its card when the readings change */
export type SensorCardView = HandlerReadingCard & { id: number };

/** Where the log comes from */
export type FlightOriginView = {
	/** Set when the log does not come from a real flight */
	badge?: string;
	details: string;
};

/** The timeline at one moment, with everything but what it does when moved */
export type TimelineView = Omit<HandlerTimeline, 'onSeek'>;

/** The stages of the flight, with the one at the current moment marked */
export function viewStageSteps(flight: Flight, currentUs: number): Array<StepperStep> {
	const currentIndex = stateIndexAt(flight, currentUs);

	return flight.stages.map((stage, index) => ({
		title: STAGE_NAMES[stage.label] ?? stage.label,
		detail: stageDetail(stage.enteredUs, stage.reason),
		status: index < currentIndex ? 'done' : index === currentIndex ? 'current' : 'pending',
		disabled: stage.enteredUs === undefined
	}));
}

function stageDetail(enteredUs: number | undefined, reason: string | undefined): string {
	if (enteredUs === undefined) return 'No se alcanzó en este log';

	return `${formatSeconds(enteredUs)}${reason ? ` · ${reason}` : ''}`;
}

/** What each sensor last measured at the current moment */
export function viewSensorCards(flight: Flight, currentUs: number): Array<SensorCardView> {
	return flight.sensors.map((track) => {
		const id = track.stream.id;
		const title = SENSOR_NAMES[track.stream.model ?? ''] ?? track.stream.name;

		const sample = latestSample(track.samples, currentUs);
		if (!sample) return { id, title, readings: [], note: 'Todavía sin datos' };

		const ageUs = currentUs - sample.timeUs;
		const stale = ageUs > STALE_AFTER_US;

		return {
			id,
			title,
			readings: viewReadings(track, sample),
			note: stale
				? `Sin datos nuevos desde hace ${formatSeconds(ageUs, 1)}`
				: `Muestra de ${formatSeconds(sample.timeUs, 3)}`,
			noteWarning: stale
		};
	});
}

/** The SI values of a sample, or its raw ones if the model of its sensor has no conversion */
function viewReadings({ stream }: SensorTrack, sample: SensorSample): Array<Reading> {
	const columns = siColumnsFor(stream.model);

	if (columns.length === 0) {
		return stream.fields.flatMap(({ name }) =>
			name === 't' ? [] : { label: name, value: String(sample.rawValues[name]) }
		);
	}

	return columns.map((column) => viewSiReading(column, sample.siValues[column]));
}

function viewSiReading(column: string, value: number | undefined): Reading {
	if (column === 'saturated') return { label: 'Saturado', value: value ? 'sí' : 'no' };

	const format = SI_COLUMNS[column];
	if (!format) return { label: column, value: value === undefined ? '—' : String(value) };

	return {
		label: format.label,
		value: value === undefined ? '—' : `${formatNumber(value, format.decimals)} ${format.unit}`
	};
}

/** The timeline of the flight, with a mark per change of stage */
export function viewTimeline(flight: Flight, currentUs: number): TimelineView {
	// A range input only stops on its steps, so its end is rounded up for it to reach the end of the flight
	const durationUs = flight.endUs - flight.startUs;
	const rangeUs = Math.ceil(durationUs / SLIDER_STEP_US) * SLIDER_STEP_US;

	return {
		min: flight.startUs,
		max: flight.startUs + rangeUs,
		step: SLIDER_STEP_US,
		value: currentUs,
		label: 'Línea de tiempo',
		valueText: formatSeconds(currentUs),
		marks: flight.transitions.map((transition) => ({
			position: rangeUs > 0 ? (transition.timeUs - flight.startUs) / rangeUs : 0,
			title: `${transition.label} · ${formatSeconds(transition.timeUs)}`
		}))
	};
}

/** The button of the playback bar, with everything but what it does when pressed */
export function viewPlaybackToggle(playing: boolean): Omit<HandlerButtonIcon, 'onClick'> {
	return playing ? { icon: 'pause', title: 'Pausar' } : { icon: 'play_arrow', title: 'Reproducir' };
}

/** The button that shows the axes of the log, with everything but what it does when pressed */
export function viewAxesToggle(visible: boolean): Omit<HandlerButtonIcon, 'onClick'> {
	return {
		icon: 'deployed_code',
		title: visible ? 'Ocultar Ejes' : 'Mostrar Ejes',
		pressed: visible
	};
}

export function viewClock(flight: Flight, currentUs: number): string {
	return `${formatSeconds(currentUs)} / ${formatSeconds(flight.endUs)}`;
}

export function viewAltitude(altitudeM: number): string {
	return `${formatNumber(altitudeM, 1)} m`;
}

/** The parachute acting at the current moment, or `undefined` if there is none */
export function viewActiveParachute(
	flight: Flight,
	currentUs: number
): HandlerParachuteIcon | undefined {
	const stage = flight.stages[stateIndexAt(flight, currentUs)];

	return stage && PARACHUTE_BY_STAGE[stage.label];
}

/** The board and the version of the firmware that wrote the log, as far as it says */
export function viewFlightOrigin(flight: Flight): FlightOriginView {
	const firmware = flight.header.json.fw as { target?: string; git?: string } | undefined;
	const simulated = firmware?.target === 'sim';
	const details = [simulated ? undefined : firmware?.target, firmware?.git];

	return {
		badge: simulated ? 'Vuelo Simulado' : undefined,
		details: details.filter(Boolean).join(' · ')
	};
}

/** What the log lost, or `undefined` if it is whole */
export function viewLogDamage(flight: Flight): string | undefined {
	if (flight.discardedBytes === 0 && flight.incompleteTailBytes === 0) return undefined;

	return `Log dañado: ${flight.discardedBytes} bytes descartados y ${flight.incompleteTailBytes} bytes incompletos al final.`;
}

/** The warning about a log older than what the viewer reads safely, or `undefined` if it is not */
export function viewLogVersion(flight: Flight): string | undefined {
	const { formatVersion } = flight.header;
	if (formatVersion >= SUPPORTED_VERSION) return undefined;

	return `Log en una versión anterior del formato (${formatVersion}; este visor lee la ${SUPPORTED_VERSION}). Sus valores pueden ser incorrectos.`;
}
