import assert from "node:assert/strict";
import { describe, test } from "node:test";

import { imuToSi, parseMount } from "../../src/models/mpu6050.ts";

const CONFIG = { accel_fs_g: 16, gyro_fs_dps: 2000 };
const RAW = { ax: 0, ay: 0, az: 0, gx: 0, gy: 0, gz: 0 };

function near(actual: number | undefined, expected: number, tolerance: number): void {
	assert.ok(actual !== undefined && Math.abs(actual - expected) <= tolerance, `${actual} is not near ${expected}`);
}

// Vectors from log-format/sensors/mpu6050.md
describe("imuToSi", () => {
	test("converts 1 g", () => {
		const si = imuToSi({ ...RAW, az: 2048 }, CONFIG);
		near(si?.az_ms2, 9.80665, 1e-5);
		near(si?.a_g, 1, 1e-9);
		assert.equal(si?.saturated, 0);
	});

	test("marks a saturated reading", () => {
		const si = imuToSi({ ...RAW, ax: -32768 }, CONFIG);
		near(si?.ax_ms2, -156.9064, 1e-4);
		assert.equal(si?.saturated, 1);
		assert.equal(imuToSi({ ...RAW, gz: 32767 }, CONFIG)?.saturated, 1);
	});

	test("converts the gyro", () => {
		near(imuToSi({ ...RAW, gz: 164 }, CONFIG)?.gz_rads, 0.1745329, 1e-6);
	});

	test("subtracts the gyro bias", () => {
		const bias = { gx_bias: 0, gy_bias: 0, gz_bias: 4 };
		near(imuToSi({ ...RAW, gz: 168 }, CONFIG, "+X+Y+Z", bias)?.gz_rads, 0.1745329, 1e-6);
	});

	test("uses the configured ranges", () => {
		const si = imuToSi({ ...RAW, ax: 16384, gx: 131 }, { accel_fs_g: 2, gyro_fs_dps: 250 });
		near(si?.ax_ms2, 9.80665, 1e-5);
		near(si?.gx_rads, 0.0174533, 1e-6);
	});

	test("applies the mount to get the body frame", () => {
		// "+Z-Y+X" means x_body = +Z_sensor, y_body = -Y_sensor and z_body = +X_sensor.
		const si = imuToSi({ ax: 2048, ay: 2048, az: 4096, gx: 164, gy: 328, gz: 656 }, CONFIG, "+Z-Y+X");
		near(si?.ax_ms2, 2 * 9.80665, 1e-5);
		near(si?.ay_ms2, -9.80665, 1e-5);
		near(si?.az_ms2, 9.80665, 1e-5);
		near(si?.gx_rads, 4 * 0.1745329, 1e-5);
		near(si?.gy_rads, -2 * 0.1745329, 1e-5);
		near(si?.gz_rads, 0.1745329, 1e-5);
	});

	test("does not convert without a usable config or mount", () => {
		assert.equal(imuToSi(RAW, undefined), undefined);
		assert.equal(imuToSi(RAW, { accel_fs_g: 3, gyro_fs_dps: 2000 }), undefined);
		assert.equal(imuToSi(RAW, CONFIG, "nonsense"), undefined);
	});
});

describe("parseMount", () => {
	test("reads the identity", () => {
		assert.deepEqual(parseMount("+X+Y+Z"), [
			{ sensorAxis: 0, sign: 1 },
			{ sensorAxis: 1, sign: 1 },
			{ sensorAxis: 2, sign: 1 },
		]);
	});

	test("rejects a repeated axis and malformed text", () => {
		assert.equal(parseMount("+X+X+Z"), undefined);
		assert.equal(parseMount("XYZ"), undefined);
	});
});
