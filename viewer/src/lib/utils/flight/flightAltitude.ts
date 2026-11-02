import { lastIndexAt, type SensorSample } from './flightTimeline.ts';

/** Below this altitude the barometer cannot tell the rocket from the rail, because of its noise */
const ON_RAIL_ALTITUDE_M = 1;

const ALTITUDE_SMOOTHING_US = 200_000;

/** The altitude of the rocket at a time */
export type AltitudePoint = {
	timeUs: number;
	altitudeM: number;
};

/**
 * When the rocket left the rail.
 *
 * A launch detected by altitude is noticed tens of meters up, so the time is taken back to when the
 * barometer last had it on the rail.
 */
export function findLiftoffUs(barometerSamples: Array<SensorSample>, launchUs: number): number {
	for (let index = lastIndexAt(barometerSamples, launchUs); index >= 0; index--) {
		const sample = barometerSamples[index]!;
		const altitudeM = sample.siValues.alt_m;

		if (altitudeM !== undefined && altitudeM <= ON_RAIL_ALTITUDE_M) return sample.timeUs;
	}

	return launchUs;
}

/** The altitude of the barometer from the liftoff on, its noise averaged out and never below the ground */
export function smoothAltitude(
	barometerSamples: Array<SensorSample>,
	liftoffUs: number
): Array<AltitudePoint> {
	const known = barometerSamples.flatMap(({ timeUs, siValues }) =>
		siValues.alt_m === undefined ? [] : { timeUs, altitudeM: siValues.alt_m }
	);
	const points: Array<AltitudePoint> = [{ timeUs: liftoffUs, altitudeM: 0 }];

	// The samples inside the window, from `windowStart` up to just before `windowEnd`
	let windowStart = 0;
	let windowEnd = 0;
	let windowSumM = 0;

	for (const { timeUs } of known) {
		while (windowEnd < known.length && known[windowEnd]!.timeUs <= timeUs + ALTITUDE_SMOOTHING_US) {
			windowSumM += known[windowEnd]!.altitudeM;
			windowEnd++;
		}

		while (known[windowStart]!.timeUs < timeUs - ALTITUDE_SMOOTHING_US) {
			windowSumM -= known[windowStart]!.altitudeM;
			windowStart++;
		}

		if (timeUs > liftoffUs) {
			points.push({ timeUs, altitudeM: Math.max(windowSumM / (windowEnd - windowStart), 0) });
		}
	}

	return points;
}

/** The altitude at a time in m, between the samples around it, or 0 before the liftoff */
export function altitudeAt(points: Array<AltitudePoint>, timeUs: number): number {
	const index = lastIndexAt(points, timeUs);

	const before = points[index];
	if (!before) return 0;

	const after = points[index + 1];
	if (!after) return before.altitudeM;

	const progress = (timeUs - before.timeUs) / (after.timeUs - before.timeUs);

	return before.altitudeM + (after.altitudeM - before.altitudeM) * progress;
}
