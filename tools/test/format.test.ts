import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { describe, test } from "node:test";

import { SiConverter } from "../src/convert.ts";
import { LogDecoder, type LogHeader } from "../src/decoder.ts";
import { csvHeader, csvLine, formatLine } from "../src/format.ts";
import { buildHeader, buildRecord, concat, u32 } from "./log_builder.ts";

const FIXTURES = join(import.meta.dirname, "../../log-format/fixtures");

function decodeMinimal() {
	const decoder = new LogDecoder();
	const records = decoder.push(readFileSync(join(FIXTURES, "minimal.BIN")));
	const converter = new SiConverter();
	return {
		header: decoder.header as LogHeader,
		rows: records.map((record) => ({ record, si: converter.convert(record) })),
	};
}

describe("formatLine", () => {
	test("writes each kind of record as one line", () => {
		const { header, rows } = decodeMinimal();
		assert.deepEqual(
			rows.map(({ record, si }) => formatLine(header, record, si)),
			[
				"1.000000 imu0 ax=0 ay=0 az=2048 gx=0 gy=0 gz=164 | ax_ms2=0.0000 ay_ms2=0.0000 az_ms2=9.8066 gx_rads=0.0000 gy_rads=0.0000 gz_rads=0.1745 a_g=1.0000 saturated=0",
				"1.010000 baro0 p_raw=415148 t_raw=519888 | p_pa=100653.2581 t_c=25.0825",
				"1.020000 state from=POWERED_ON to=ARMED reason=ARM_SWITCH_ON",
				"1.030000 status alt_cm=-125 flags=arm_switch,imu_ok,baro_ok",
				"1.040000 calib gx_bias=165 gy_bias=-2 gz_bias=3 p0_pa=101325",
			],
		);
	});

	test("names no bits as none, and shows an enum value without a label as a number", () => {
		const header = buildHeader({
			enums: { mode: ["OFF"] },
			streams: [
				{ id: 1, name: "s", fields: "t:u32,m:u8,f:u8", enums: { m: "mode" }, bits: { f: ["a", "b"] } },
			],
		});
		const decoder = new LogDecoder();
		const [zero] = decoder.push(concat(header, buildRecord(1, [...u32(0), 0, 0])));
		const [other] = decoder.push(buildRecord(1, [...u32(0), 9, 2]));
		const log = decoder.header as LogHeader;
		assert.ok(zero && other);
		assert.equal(formatLine(log, zero, {}), "0.000000 s m=OFF f=none");
		assert.equal(formatLine(log, other, {}), "0.000000 s m=9 f=b");
	});
});

describe("csv", () => {
	test("writes the columns of each stream", () => {
		const { header } = decodeMinimal();
		assert.deepEqual(
			header.streams.map((stream) => csvHeader(header, stream)),
			[
				"t_us,ax,ay,az,gx,gy,gz,ax_ms2,ay_ms2,az_ms2,gx_rads,gy_rads,gz_rads,a_g,saturated",
				"t_us,p_raw,t_raw,p_pa,t_c,alt_m",
				"t_us,from,from_label,to,to_label,reason,reason_label",
				"t_us,alt_cm,flags",
				"t_us,gx_bias,gy_bias,gz_bias,p0_pa",
			],
		);
	});

	test("writes values that match the columns", () => {
		const { header, rows } = decodeMinimal();
		for (const { record, si } of rows) {
			const columns = csvHeader(header, record.stream).split(",");
			assert.equal(csvLine(header, record, si).split(",").length, columns.length, record.stream.name);
		}
		const state = rows[2];
		assert.ok(state);
		assert.equal(csvLine(header, state.record, state.si), "1020000,0,POWERED_ON,1,ARMED,1,ARM_SWITCH_ON");
	});

	test("leaves a value the record does not have empty", () => {
		const { header, rows } = decodeMinimal();
		const baro = rows[1];
		assert.ok(baro);
		assert.match(csvLine(header, baro.record, baro.si), /,$/);
	});
});
