import { Quaternion } from 'three';

import { lastIndexAt, type SensorSample } from './flightTimeline.ts';

/** Over a longer gap the rate is unknown, so the attitude is kept instead of being integrated */
const MAX_GYRO_GAP_US = 500_000;

/** The rocket before the liftoff: the rail is assumed to be vertical */
const ON_RAIL_ATTITUDE = new Quaternion();

/** The orientation of the rocket from a time on */
export type AttitudePoint = {
	timeUs: number;
	/** Rotates the body frame to the world frame, whose z points up and whose x and y are the body's at liftoff */
	attitude: Quaternion;
};

/**
 * Integrates the gyro of the IMU, in the body frame and without bias, from the liftoff on.
 *
 * Assumes the rocket was on the rail until then. Nothing corrects its drift, so the error grows
 * during the flight.
 */
export function integrateAttitude(
	imuSamples: Array<SensorSample>,
	liftoffUs: number
): Array<AttitudePoint> {
	const points: Array<AttitudePoint> = [{ timeUs: liftoffUs, attitude: ON_RAIL_ATTITUDE }];
	const attitude = new Quaternion();
	const rotationStep = new Quaternion();
	let lastTimeUs = liftoffUs;

	for (const { timeUs, siValues } of imuSamples) {
		if (timeUs <= liftoffUs) continue;

		const { gx_rads: gx, gy_rads: gy, gz_rads: gz } = siValues;
		if (gx === undefined || gy === undefined || gz === undefined) continue;

		const gapUs = timeUs - lastTimeUs;
		lastTimeUs = timeUs;
		if (gapUs > MAX_GYRO_GAP_US) continue;

		const rate = Math.hypot(gx, gy, gz);
		if (rate > 0) {
			const halfAngle = (rate * gapUs) / 1e6 / 2;
			const scale = Math.sin(halfAngle) / rate;
			rotationStep.set(gx * scale, gy * scale, gz * scale, Math.cos(halfAngle));

			// The rates are in the body frame, so each step is applied on the body's side
			attitude.multiply(rotationStep).normalize();
		}

		points.push({ timeUs, attitude: attitude.clone() });
	}

	return points;
}

/** The latest attitude at a time, or the one on the rail before the liftoff. Must not be modified */
export function attitudeAt(points: Array<AttitudePoint>, timeUs: number): Quaternion {
	return points[lastIndexAt(points, timeUs)]?.attitude ?? ON_RAIL_ATTITUDE;
}
