import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, test } from 'node:test';
import { Vector3 } from 'three';

import { LogFormatError } from '../../tools/src/decoder.ts';
import {
	altitudeAt,
	findLiftoffUs,
	smoothAltitude
} from '../src/lib/utils/flight/flightAltitude.ts';
import { attitudeAt, integrateAttitude } from '../src/lib/utils/flight/flightAttitude.ts';
import { reconstructFlight } from '../src/lib/utils/flight/flightReconstruction.ts';
import {
	latestSample,
	type SensorSample,
	stateIndexAt
} from '../src/lib/utils/flight/flightTimeline.ts';

const FIXTURES = join(import.meta.dirname, '../../log-format/fixtures');
const SIM = join(import.meta.dirname, '../../firmware/.pio/build/sim/program');
const skipSim = existsSync(SIM) ? false : 'the simulation is not built: run make test';

function fixture(name: string): Uint8Array {
	return readFileSync(join(FIXTURES, `${name}.BIN`));
}

function gyroSamples(
	gx: number,
	gy: number,
	gz: number,
	fromUs: number,
	count: number,
	stepUs = 10_000
): Array<SensorSample> {
	return Array.from({ length: count }, (_, i) => ({
		timeUs: fromUs + (i + 1) * stepUs,
		rawValues: {},
		siValues: { gx_rads: gx, gy_rads: gy, gz_rads: gz }
	}));
}

function baroSample(timeUs: number, altM: number): SensorSample {
	return { timeUs, rawValues: {}, siValues: { alt_m: altM } };
}

function assertNear(actual: number, expected: number, tolerance: number): void {
	assert.ok(Math.abs(actual - expected) <= tolerance, `${actual} is not near ${expected}`);
}

describe('reconstructFlight', () => {
	test('rebuilds the stages and the state at each time', () => {
		const flight = reconstructFlight(fixture('minimal'));
		assert.equal(flight.startUs, 1_000_000);
		assert.equal(flight.endUs, 1_040_000);
		assert.deepEqual(
			flight.stages.map((stage) => stage.label),
			['POWERED_ON', 'ARMED', 'IN_FLIGHT', 'APOGEE', 'STABILIZATION', 'DESCENT', 'WAITING']
		);
		// The log starts already powered on, and it never leaves the rail.
		assert.equal(flight.stages[0]?.enteredUs, flight.startUs);
		assert.deepEqual(
			{ enteredUs: flight.stages[1]?.enteredUs, reason: flight.stages[1]?.reason },
			{ enteredUs: 1_020_000, reason: 'ARM_SWITCH_ON' }
		);
		assert.equal(flight.stages[2]?.enteredUs, undefined);
		assert.equal(stateIndexAt(flight, 1_019_999), 0);
		assert.equal(stateIndexAt(flight, 1_020_000), 1);
		assert.deepEqual(flight.attitudePoints, []);
		assert.equal(altitudeAt(flight.altitudePoints, 1_040_000), 0);
	});

	test('finds each sensor and its latest sample, converted', () => {
		const flight = reconstructFlight(fixture('minimal'));
		assert.deepEqual(
			flight.sensors.map((track) => track.stream.name),
			['imu0', 'baro0']
		);
		const imu = flight.sensors[0]?.samples ?? [];
		assert.equal(latestSample(imu, 999_999), undefined);
		assertNear(latestSample(imu, 1_500_000)?.siValues.a_g ?? 0, 1, 1e-6);
	});

	test('reports the damage of a log', () => {
		assert.equal(reconstructFlight(fixture('corrupt')).discardedBytes, 18);
		assert.equal(reconstructFlight(fixture('truncated')).incompleteTailBytes, 9);
	});

	test('rejects what it cannot show', () => {
		assert.throws(() => reconstructFlight(new TextEncoder().encode('hello')), LogFormatError);
		assert.throws(() => reconstructFlight(new Uint8Array(0)), LogFormatError);
		const headerOnly = fixture('minimal');
		const headerSize = new DataView(headerOnly.buffer, headerOnly.byteOffset).getUint16(6, true);
		assert.throws(() => reconstructFlight(headerOnly.subarray(0, headerSize)), /no records$/);
	});

	test('names the versions when a log in an older one has no records it can read', () => {
		const older = new Uint8Array(fixture('minimal'));
		older[4] = 0;
		const headerSize = new DataView(older.buffer).getUint16(6, true);

		assert.throws(
			() => reconstructFlight(older.subarray(0, headerSize)),
			/no records \(format version 0, older than the supported 1\)/
		);
	});
});

describe('integrateAttitude', () => {
	const nose = (points: ReturnType<typeof integrateAttitude>, timeUs: number) =>
		new Vector3(0, 0, 1).applyQuaternion(attitudeAt(points, timeUs));

	test('keeps the rocket on the rail until the liftoff', () => {
		const points = integrateAttitude(gyroSamples(0, 5, 0, 0, 100), 1_000_000);
		assert.equal(nose(points, 999_999).z, 1);
		assert.equal(nose(points, 1_000_000).z, 1);
	});

	test('a pitch rate tilts the nose away from the vertical', () => {
		const points = integrateAttitude(gyroSamples(0, Math.PI / 2, 0, 0, 100), 0);
		const tilted = nose(points, 1_000_000);
		// A positive rotation around y takes z towards +x.
		assertNear(tilted.z, 0, 1e-6);
		assertNear(tilted.x, 1, 1e-6);
		assertNear(nose(points, 500_000).z, Math.SQRT1_2, 1e-6);
	});

	test('a roll rate turns the rocket around its nose', () => {
		const points = integrateAttitude(gyroSamples(0, 0, Math.PI, 0, 100), 0);
		assertNear(nose(points, 1_000_000).z, 1, 1e-6);
		const side = new Vector3(1, 0, 0).applyQuaternion(attitudeAt(points, 1_000_000));
		assertNear(side.x, -1, 1e-6);
	});

	test("applies each rate on the body's axes, not on the world's", () => {
		// 90° of pitch and then 90° of roll: the nose stays where the pitch left it.
		const pitch = gyroSamples(0, Math.PI / 2, 0, 0, 100);
		const roll = gyroSamples(0, 0, Math.PI / 2, 1_000_000, 100);
		const tilted = nose(integrateAttitude([...pitch, ...roll], 0), 2_000_000);
		assertNear(tilted.x, 1, 1e-6);
	});

	test('does not integrate across a gap in the data', () => {
		const samples = [
			...gyroSamples(0, 1, 0, 0, 1, 10_000),
			...gyroSamples(0, 1, 0, 5_000_000, 1, 10_000)
		];
		samples[1]!.timeUs = 5_000_000;
		const points = integrateAttitude(samples, 0);
		assertNear(nose(points, 5_000_000).z, Math.cos(0.01), 1e-6);
	});
});

describe('altitude', () => {
	test('is zero until the liftoff, and is interpolated after it', () => {
		const points = smoothAltitude(
			[baroSample(1_000_000, 0.4), baroSample(2_000_000, 10), baroSample(3_000_000, 20)],
			1_000_000
		);
		assert.equal(altitudeAt(points, 999_999), 0);
		assert.equal(altitudeAt(points, 1_000_000), 0);
		assert.equal(altitudeAt(points, 2_500_000), 15);
		assert.equal(altitudeAt(points, 9_000_000), 20);
	});

	test('averages out the noise, and never goes below the ground', () => {
		const noisy = [0.6, -0.6, 0.6, -0.6, 0.6].map((altM, i) =>
			baroSample(1_000_000 + i * 40_000, altM)
		);
		const points = smoothAltitude(noisy, 0);
		assertNear(points[3]?.altitudeM ?? -1, 0.12, 1e-9);
		const below = smoothAltitude([baroSample(1_000_000, -3)], 0);
		assert.equal(below[1]?.altitudeM, 0);
	});

	test('a launch noticed in the air is taken back to the rail', () => {
		const baro = [baroSample(1_000_000, 0.2), baroSample(2_000_000, 5), baroSample(3_000_000, 25)];
		assert.equal(findLiftoffUs(baro, 3_000_000), 1_000_000);
		assert.equal(findLiftoffUs([], 3_000_000), 3_000_000);
	});
});

describe('simulated flight', { skip: skipSim }, () => {
	const { stdout, stderr } = skipSim
		? { stdout: Buffer.alloc(0), stderr: Buffer.alloc(0) }
		: spawnSync(SIM, { maxBuffer: 1 << 24 });
	const truth = /apogee=([\d.]+) s at ([\d.]+) m landing=([\d.]+) s/.exec(stderr.toString());

	test('recovers its apogee', () => {
		assert.ok(truth);
		const flight = reconstructFlight(stdout);
		assertNear(flight.maxAltitudeM, Number(truth[2]), 2);
	});

	test('rebuilds the attitude of each phase', () => {
		assert.ok(truth);
		const flight = reconstructFlight(stdout);
		const tiltDeg = (timeUs: number) => {
			const noseUp = new Vector3(0, 0, 1).applyQuaternion(
				attitudeAt(flight.attitudePoints, timeUs)
			).z;
			return (Math.acos(Math.min(noseUp, 1)) * 180) / Math.PI;
		};
		const apogeeUs = Number(truth[1]) * 1e6;
		const landingUs = Number(truth[3]) * 1e6;

		// It goes straight up, even though it rolls at up to 10 rad/s.
		assert.ok(tiltDeg(apogeeUs) < 1, `tilt ${tiltDeg(apogeeUs)} at the apogee`);
		// Under the parachute it swings by up to 15°, so it lands that far from the vertical at most.
		for (let timeUs = apogeeUs; timeUs < landingUs; timeUs += 500_000) {
			assert.ok(tiltDeg(timeUs) < 20, `tilt ${tiltDeg(timeUs)} under the parachute at ${timeUs}`);
		}
		// Then it falls by 90° from there.
		assertNear(tiltDeg(flight.endUs), 90, 20);
		assertNear(altitudeAt(flight.altitudePoints, flight.endUs), 0, 0.5);
	});

	test('the gyro and the accelerometer agree on where up is', () => {
		const flight = reconstructFlight(stdout);
		const imu = flight.sensors[0]?.samples ?? [];
		const upFromAccel = (timeUs: number) => {
			const { siValues } = latestSample(imu, timeUs) as SensorSample;
			return new Vector3(siValues.ax_ms2, siValues.ay_ms2, siValues.az_ms2)
				.normalize()
				.applyQuaternion(attitudeAt(flight.attitudePoints, timeUs));
		};
		// On the rail the rocket is upright, so the measured force points up along its nose.
		assert.ok(upFromAccel(10_000_000).z > 0.99, `up z ${upFromAccel(10_000_000).z} on the rail`);
		// Lying on the ground, the force is along another body axis. The attitude must still take it to the
		// world's up, within what the parachute's swing left unexplained.
		const atEnd = upFromAccel(flight.endUs).z;
		assert.ok(atEnd > Math.cos((20 * Math.PI) / 180), `up z ${atEnd} on the ground`);
	});
});
