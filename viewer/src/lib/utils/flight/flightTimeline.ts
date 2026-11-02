import type { Flight } from './flightReconstruction.ts';

/** One record of a stream, with its time and its values */
export type SensorSample = {
	timeUs: number;
	rawValues: Record<string, number>;
	siValues: Record<string, number>;
};

/** Index of the last item at or before a time, or -1 if every item is later */
export function lastIndexAt(items: Array<{ timeUs: number }>, timeUs: number): number {
	let low = 0;
	let high = items.length;

	while (low < high) {
		const middle = (low + high) >> 1;

		if (items[middle]!.timeUs <= timeUs) low = middle + 1;
		else high = middle;
	}

	return low - 1;
}

/** The latest sample at a time, or `undefined` if there is none yet */
export function latestSample(
	samples: Array<SensorSample>,
	timeUs: number
): SensorSample | undefined {
	return samples[lastIndexAt(samples, timeUs)];
}

/** Index in `flight.stages` of the state of the flight at a time */
export function stateIndexAt(flight: Flight, timeUs: number): number {
	const transition = flight.transitions[lastIndexAt(flight.transitions, timeUs)];

	return transition?.stateIndex ?? flight.initialStateIndex;
}
