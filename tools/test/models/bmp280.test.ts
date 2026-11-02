import assert from "node:assert/strict";
import { describe, test } from "node:test";

import { altitudeM, baroToSi, compensate } from "../../src/models/bmp280.ts";

const T = [27504, 26435, -1000];
const P = [36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000];
const CALIB = { T, P };

function near(actual: number | undefined, expected: number, tolerance: number): void {
	assert.ok(actual !== undefined && Math.abs(actual - expected) <= tolerance, `${actual} is not near ${expected}`);
}

// Vectors from log-format/sensors/bmp280.md
describe("compensate", () => {
	test("matches the datasheet's example", () => {
		const { pPa, tC, tFine } = compensate(415148, 519888, T, P);
		assert.equal(tFine, 128422);
		near(tC, 25.0825, 1e-4);
		near(pPa, 100653.26, 0.01);
	});

	test("avoids a division by zero", () => {
		assert.equal(compensate(415148, 519888, T, [0, 0, 0, 0, 0, 0, 0, 0, 0]).pPa, 0);
	});
});

describe("altitudeM", () => {
	test("is zero at the reference", () => {
		assert.equal(altitudeM(101325, 101325), 0);
	});

	test("matches the values the firmware's tests use", () => {
		near(altitudeM(100000, 101325), 110.901, 1e-3);
		near(altitudeM(95000, 101325), 540.418, 1e-3);
	});
});

describe("baroToSi", () => {
	test("converts a measurement", () => {
		const si = baroToSi({ p_raw: 415148, t_raw: 519888 }, CALIB);
		near(si?.p_pa, 100653.26, 0.01);
		near(si?.t_c, 25.0825, 1e-4);
		assert.equal(si?.alt_m, undefined);
	});

	test("adds the altitude once there is a reference pressure", () => {
		const si = baroToSi({ p_raw: 415148, t_raw: 519888 }, CALIB, 101325);
		assert.ok(si?.alt_m !== undefined && si.alt_m > 0);
	});

	test("does not convert a skipped measurement", () => {
		assert.equal(baroToSi({ p_raw: 0x80000, t_raw: 519888 }, CALIB), undefined);
		assert.equal(baroToSi({ p_raw: 415148, t_raw: 0x80000 }, CALIB), undefined);
	});

	test("does not convert without a calibration", () => {
		assert.equal(baroToSi({ p_raw: 415148, t_raw: 519888 }, undefined), undefined);
	});
});
