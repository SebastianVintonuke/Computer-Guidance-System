import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { join } from "node:path";
import { describe, test } from "node:test";

import { SiConverter } from "../src/convert.ts";
import { LogDecoder, type DecodedRecord, type LogHeader } from "../src/decoder.ts";
import { enumLabel } from "../src/format.ts";

// Built by make test or make sim. The simulation runs the real firmware, so this tests the whole way
// from the sensors' registers to the decoder.
const SIM = join(import.meta.dirname, "../../firmware/.pio/build/sim/program");
const skip = existsSync(SIM) ? false : "the simulation is not built: run make test";

const EXPECTED_TRANSITIONS = [
	"POWERED_ON BOOT",
	"ARMED ARM_SWITCH_ON",
	"IN_FLIGHT LAUNCH_ACCEL",
	"APOGEE APOGEE_BARO",
	"STABILIZATION APOGEE_ACTION_DONE",
	"DESCENT MAIN_ALTITUDE",
	"WAITING LANDED",
];

function fly(seed: number) {
	const { status, stdout, stderr } = spawnSync(SIM, [String(seed)], { maxBuffer: 1 << 24 });
	assert.equal(status, 0);
	const truth =
		/liftoff=([\d.]+) s apogee=([\d.]+) s at ([\d.]+) m landing=([\d.]+) s at ([\d.]+) m\/s drogue=(-?[\d.]+) s main=(-?[\d.]+) s at ([\d.]+) m/.exec(
			stderr.toString(),
		);
	assert.ok(truth);

	const beeps = /beeps: before_flight=(\d+) in_flight=(\d+) after_landing=(\d+)/.exec(stderr.toString());
	assert.ok(beeps);

	const decoder = new LogDecoder();
	const records = decoder.push(stdout);
	decoder.finish();
	return {
		beepsBeforeFlight: Number(beeps[1]),
		beepsInFlight: Number(beeps[2]),
		beepsAfterLanding: Number(beeps[3]),
		decoder,
		header: decoder.header as LogHeader,
		records,
		liftoffS: Number(truth[1]),
		apogeeS: Number(truth[2]),
		apogeeM: Number(truth[3]),
		landingS: Number(truth[4]),
		landingSpeedMs: Number(truth[5]),
		drogueS: Number(truth[6]),
		mainS: Number(truth[7]),
		mainAltitudeM: Number(truth[8]),
	};
}

function ofStream(records: DecodedRecord[], name: string): DecodedRecord[] {
	return records.filter((record) => record.stream.name === name);
}

describe("simulated flight", { skip }, () => {
	for (const seed of [1, 2, 3]) {
		test(`goes through every state, each one on time, with seed ${seed}`, () => {
			const { decoder, header, records, liftoffS, apogeeS, landingS } = fly(seed);
			assert.equal(decoder.discardedBytes, 0);
			assert.equal(decoder.incompleteTailBytes, 0);

			const states = ofStream(records, "state");
			const label = (record: DecodedRecord, field: string) =>
				enumLabel(header, record.stream, field, record.values[field] as number);
			assert.deepEqual(
				states.map((record) => `${label(record, "to")} ${label(record, "reason")}`),
				EXPECTED_TRANSITIONS,
			);

			const seconds = states.map((record) => record.tUs / 1e6);
			// The H68 starts gently: over launch_g from 0.16 s after ignition, with the motor's vibration around it.
			assert.ok(seconds[2]! > liftoffS && seconds[2]! < liftoffS + 1, `launch at ${seconds[2]}`);
			assert.ok(seconds[3]! > apogeeS && seconds[3]! < apogeeS + 2, `apogee at ${seconds[3]}`);
			assert.ok(seconds[6]! > landingS && seconds[6]! < landingS + 10, `landing at ${seconds[6]}`);
		});

		test(`opens each parachute when the firmware orders it, with seed ${seed}`, () => {
			const { records, drogueS, mainS, mainAltitudeM, landingSpeedMs } = fly(seed);
			const seconds = ofStream(records, "state").map((record) => record.tUs / 1e6);
			// The rocket obeys the order in the same loop that logs it.
			assert.ok(Math.abs(drogueS - seconds[3]!) < 0.002, `drogue at ${drogueS}, ordered at ${seconds[3]}`);
			assert.ok(Math.abs(mainS - seconds[5]!) < 0.002, `main at ${mainS}, ordered at ${seconds[5]}`);
			assert.ok(mainAltitudeM < 150 && mainAltitudeM > 130, `main at ${mainAltitudeM} m`);
			// The H68 rocket comes down at 7.8 m/s with both parachutes. The rules ask for at most 10 m/s.
			assert.ok(landingSpeedMs < 10, `landed at ${landingSpeedMs} m/s`);
		});
	}

	test("the buzzer sounds on the ground and stays silent in the air", () => {
		const { beepsBeforeFlight, beepsInFlight, beepsAfterLanding } = fly(1);
		// The boot beep, then 1 beep every 2 s until the 7.2 s of arming, then 2 every 2 s until the launch.
		assert.ok(beepsBeforeFlight > 10, `${beepsBeforeFlight} before the flight`);
		assert.equal(beepsInFlight, 0);
		// The beacon starts when the landing is detected, and the simulation goes on for 20 s after the landing.
		assert.ok(beepsAfterLanding >= 5, `${beepsAfterLanding} after the landing`);
	});

	test("the log says it comes from the simulation", () => {
		const { header } = fly(1);
		assert.equal((header.json.fw as { target: string }).target, "sim");
	});

	test("the log recovers the ground pressure, the gyro bias and the apogee", () => {
		const { records, apogeeM } = fly(1);
		const [calib] = ofStream(records, "calib");
		assert.ok(calib);
		assert.ok(Math.abs((calib.values.p0_pa as number) - 100800) < 5, `p0 ${calib.values.p0_pa}`);
		assert.ok(Math.abs((calib.values.gx_bias as number) - 19) <= 2, `gx bias ${calib.values.gx_bias}`);

		const converter = new SiConverter();
		let highestM = 0;
		for (const record of records) {
			const si = converter.convert(record);
			if (record.stream.name === "baro0" && typeof si.alt_m === "number") highestM = Math.max(highestM, si.alt_m);
		}
		assert.ok(Math.abs(highestM - apogeeM) < 2, `highest ${highestM}, real ${apogeeM}`);
	});
});
