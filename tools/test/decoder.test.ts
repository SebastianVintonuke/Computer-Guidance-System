import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { describe, test } from "node:test";

import { LogDecoder, LogFormatError, olderVersionNote, type DecodedRecord, type LogHeader } from "../src/decoder.ts";
import { buildHeader, buildRecord, concat, u32 } from "./log_builder.ts";

const FIXTURES = join(import.meta.dirname, "../../log-format/fixtures");
const STREAM = { id: 1, name: "s", fields: "t:u32,v:i16" };

function decodeInChunks(bytes: Uint8Array, chunkSize: number): { decoder: LogDecoder; records: DecodedRecord[] } {
	const decoder = new LogDecoder();
	const records: DecodedRecord[] = [];
	for (let i = 0; i < bytes.length; i += chunkSize) {
		records.push(...decoder.push(bytes.subarray(i, i + chunkSize)));
	}
	decoder.finish();
	return { decoder, records };
}

function withStream(...records: Uint8Array[]): Uint8Array {
	return concat(buildHeader({ streams: [STREAM] }), ...records);
}

describe("fixtures", () => {
	for (const name of ["minimal", "truncated", "corrupt"]) {
		// One byte at a time and everything at once must give the same result, as a live board and a file do.
		for (const chunkSize of [1, 7, 64, 1 << 20]) {
			test(`${name} decodes as expected in chunks of ${chunkSize}`, () => {
				const bytes = readFileSync(join(FIXTURES, `${name}.BIN`));
				const expected = JSON.parse(readFileSync(join(FIXTURES, `${name}.expected.json`), "utf8"));
				const { decoder, records } = decodeInChunks(bytes, chunkSize);

				assert.equal(decoder.header?.formatVersion, expected.format_version);
				assert.equal(decoder.header?.headerSize, expected.header_size);
				assert.deepEqual(decoder.header?.json.session, { boot: expected.session });
				assert.equal(decoder.discardedBytes, expected.discarded_bytes);
				assert.equal(decoder.incompleteTailBytes, expected.incomplete_tail_bytes);
				assert.deepEqual(
					records.map((record) => ({ stream: record.stream.name, ...record.values })),
					expected.records,
				);
			});
		}
	}
});

describe("header", () => {
	test("waits for the whole header", () => {
		const bytes = buildHeader({ streams: [STREAM] });
		const decoder = new LogDecoder();
		decoder.push(bytes.subarray(0, 100));
		assert.ok(!decoder.header);
		decoder.push(bytes.subarray(100));
		const header = decoder.header as LogHeader | undefined;
		assert.equal(header?.streams[0]?.name, "s");
	});

	test("rejects data without the magic as soon as it sees it", () => {
		assert.throws(() => new LogDecoder().push(new Uint8Array([0x43, 0x00])), LogFormatError);
	});

	test("rejects a newer format version with a clear message", () => {
		const bytes = buildHeader({ streams: [] }, 2);
		assert.throws(() => new LogDecoder().push(bytes), /format version 2 is newer than the supported 1/);
	});

	test("reads an older format version", () => {
		const record = buildRecord(1, [...u32(1000), 7, 0]);
		const decoder = new LogDecoder();
		const records = decoder.push(concat(buildHeader({ streams: [STREAM] }, 0), record));
		assert.equal(decoder.header?.formatVersion, 0);
		assert.equal(records[0]?.values.v, 7);
	});

	test("names the versions when it cannot read the header of an older one", () => {
		const bytes = buildHeader({}, 0);
		assert.throws(() => new LogDecoder().push(bytes), /no stream list \(format version 0, older than the supported 1\)/);
	});

	test("notes only a version older than the supported one", () => {
		assert.equal(olderVersionNote(0), "format version 0, older than the supported 1");
		assert.equal(olderVersionNote(1), undefined);
		assert.equal(olderVersionNote(2), undefined);
	});

	test("rejects a header size that is not a multiple of 512", () => {
		const bytes = new Uint8Array([0x43, 0x47, 0x53, 0x4c, 1, 0, 0x01, 0x02]);
		assert.throws(() => new LogDecoder().push(bytes), /invalid header size: 513/);
	});

	test("rejects invalid JSON", () => {
		const bytes = buildHeader({});
		bytes.set(new TextEncoder().encode("{oops"), 8);
		assert.throws(() => new LogDecoder().push(bytes), LogFormatError);
	});

	test("rejects streams it cannot read", () => {
		const invalid = [
			{ streams: [{ id: 0, name: "s", fields: "t:u32" }] },
			{ streams: [{ id: 255, name: "s", fields: "t:u32" }] },
			{ streams: [{ id: 1, name: "s", fields: "v:u32" }] },
			{ streams: [{ id: 1, name: "s", fields: "t:u32,v:u64" }] },
			{ streams: [{ id: 1, name: "s", fields: "t:u32,V:u8" }] },
			{
				streams: [
					{ id: 1, name: "a", fields: "t:u32" },
					{ id: 1, name: "b", fields: "t:u32" },
				],
			},
		];
		for (const json of invalid) {
			assert.throws(() => new LogDecoder().push(buildHeader(json)), LogFormatError, JSON.stringify(json));
		}
	});

	test("ignores unknown keys", () => {
		const bytes = buildHeader({ future: 1, streams: [{ ...STREAM, future: 2 }] });
		const decoder = new LogDecoder();
		decoder.push(bytes);
		assert.equal(decoder.header?.json.future, 1);
	});

	test("finishing without a header is an error", () => {
		const decoder = new LogDecoder();
		decoder.push(new Uint8Array([0x43]));
		assert.throws(() => decoder.finish(), /before its header was complete/);
	});
});

describe("records", () => {
	test("reads every field type in little-endian", () => {
		const fields = "t:u32,a:u8,b:i8,c:u16,d:i16,e:u32,f:i32,g:f32";
		const header = buildHeader({ streams: [{ id: 9, name: "all", fields }] });
		const payload = [
			...u32(7),
			0xff,
			0xff,
			0xfe,
			0xff,
			0xfe,
			0xff,
			...u32(0xfffffffe),
			...u32(0xfffffffe),
			0x00,
			0x00,
			0xc0,
			0x3f,
		];
		const { records } = decodeInChunks(concat(header, buildRecord(9, payload)), 1 << 20);
		assert.deepEqual(records[0]?.values, {
			t: 7,
			a: 255,
			b: -1,
			c: 65534,
			d: -2,
			e: 4294967294,
			f: -2,
			g: 1.5,
		});
	});

	test("waits for a whole record before returning it", () => {
		const record = buildRecord(1, [...u32(1), 5, 0]);
		const decoder = new LogDecoder();
		decoder.push(buildHeader({ streams: [STREAM] }));
		assert.deepEqual(decoder.push(record.subarray(0, 5)), []);
		assert.equal(decoder.push(record.subarray(5))[0]?.values.v, 5);
	});

	test("recovers a valid record hidden by a false start", () => {
		// The sync byte and valid id make the decoder try a record that overlaps the real one.
		const garbage = new Uint8Array([0xa5, 0x01, 0x12]);
		const real = buildRecord(1, [...u32(1), 5, 0]);
		const { decoder, records } = decodeInChunks(withStream(garbage, real), 1);
		assert.equal(records.length, 1);
		assert.equal(decoder.discardedBytes, 3);
	});

	test("discards a record with an invalid CRC", () => {
		const bad = buildRecord(1, [...u32(1), 5, 0]);
		bad[bad.length - 1] = (bad[bad.length - 1] ?? 0) ^ 0xff;
		const good = buildRecord(1, [...u32(2), 6, 0]);
		const { decoder, records } = decodeInChunks(withStream(bad, good), 1 << 20);
		assert.deepEqual(
			records.map((record) => record.values.v),
			[6],
		);
		assert.equal(decoder.discardedBytes, bad.length);
	});

	test("discards a record of an unknown stream", () => {
		const unknown = buildRecord(77, [1, 2]);
		const good = buildRecord(1, [...u32(2), 6, 0]);
		const { decoder, records } = decodeInChunks(withStream(unknown, good), 1 << 20);
		assert.equal(records.length, 1);
		assert.equal(decoder.discardedBytes, unknown.length);
	});

	test("leaves an incomplete record as the tail, without an error", () => {
		const record = buildRecord(1, [...u32(1), 5, 0]);
		const { decoder, records } = decodeInChunks(withStream(record.subarray(0, 4)), 1 << 20);
		assert.equal(records.length, 0);
		assert.equal(decoder.incompleteTailBytes, 4);
		assert.equal(decoder.discardedBytes, 0);
	});
});

describe("time", () => {
	function times(...values: number[]): DecodedRecord[] {
		const bytes = withStream(...values.map((t) => buildRecord(1, [...u32(t), 0, 0])));
		return decodeInChunks(bytes, 1 << 20).records;
	}

	test("undoes a wrap-around of the clock", () => {
		const records = times(0xfffffff0, 0x10, 0x20);
		assert.deepEqual(
			records.map((record) => record.tUs),
			[0xfffffff0, 2 ** 32 + 0x10, 2 ** 32 + 0x20],
		);
	});

	test("keeps each stream's own wrap-around", () => {
		const header = buildHeader({
			streams: [STREAM, { id: 2, name: "other", fields: "t:u32" }],
		});
		const bytes = concat(
			header,
			buildRecord(1, [...u32(0xfffffff0), 0, 0]),
			buildRecord(1, [...u32(0x10), 0, 0]),
			buildRecord(2, u32(0xfffffff8)),
		);
		const { records } = decodeInChunks(bytes, 1 << 20);
		assert.equal(records[2]?.tUs, 0xfffffff8);
	});

	test("a small step back is not a wrap-around", () => {
		assert.equal(times(1000, 900)[1]?.tUs, 900);
	});

	test("summarizes each stream with its longest gap", () => {
		const bytes = withStream(...[1000, 2000, 12000, 13000].map((t) => buildRecord(1, [...u32(t), 0, 0])));
		const { decoder } = decodeInChunks(bytes, 1 << 20);
		assert.deepEqual(decoder.summaries(), [{ name: "s", records: 4, firstUs: 1000, lastUs: 13000, maxGapUs: 10000 }]);
	});
});
