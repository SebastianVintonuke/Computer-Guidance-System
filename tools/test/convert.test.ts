import assert from "node:assert/strict";
import { describe, test } from "node:test";

import { SiConverter, siColumnsFor } from "../src/convert.ts";
import type { DecodedRecord, Stream } from "../src/decoder.ts";

function stream(overrides: Partial<Stream>): Stream {
	return { id: 1, name: "s", fields: [], payloadSize: 0, ...overrides };
}

const IMU = stream({ name: "imu0", model: "MPU6050", config: { accel_fs_g: 16, gyro_fs_dps: 2000 } });
const BARO = stream({
	name: "baro0",
	model: "BMP280",
	calib: { T: [27504, 26435, -1000], P: [36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000] },
});
const CALIB = stream({ name: "calib" });

function record(s: Stream, values: Record<string, number>): DecodedRecord {
	return { stream: s, values, tUs: 0 };
}

describe("SiConverter", () => {
	test("leaves a stream of an unknown model raw", () => {
		const converter = new SiConverter();
		assert.deepEqual(converter.convert(record(stream({ model: "FUTURE" }), { t: 1 })), {});
		assert.deepEqual(siColumnsFor("FUTURE"), []);
		assert.deepEqual(siColumnsFor(undefined), []);
	});

	test("uses the latest calib record for the gyro bias", () => {
		const converter = new SiConverter();
		const sample = { ax: 0, ay: 0, az: 0, gx: 0, gy: 0, gz: 168 };
		const before = converter.convert(record(IMU, sample));

		converter.convert(record(CALIB, { gx_bias: 0, gy_bias: 0, gz_bias: 4, p0_pa: 101325 }));
		const after = converter.convert(record(IMU, sample));

		assert.ok(Math.abs((before.gz_rads ?? 0) - 0.178789) < 1e-5);
		assert.ok(Math.abs((after.gz_rads ?? 0) - 0.1745329) < 1e-5);
	});

	test("adds the altitude only after the calib record", () => {
		const converter = new SiConverter();
		const measurement = { p_raw: 415148, t_raw: 519888 };
		assert.equal(converter.convert(record(BARO, measurement)).alt_m, undefined);

		converter.convert(record(CALIB, { gx_bias: 0, gy_bias: 0, gz_bias: 0, p0_pa: 101325 }));
		assert.ok((converter.convert(record(BARO, measurement)).alt_m ?? 0) > 0);
	});
});
