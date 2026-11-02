import { crc8 } from "../src/crc8.ts";

/**
 * Builds a log preamble and header for a test.
 *
 * @param json The header object.
 * @param version The format version.
 * @returns The bytes, padded to 512.
 */
export function buildHeader(json: unknown, version = 1): Uint8Array {
	const body = new TextEncoder().encode(JSON.stringify(json));
	const size = Math.ceil((8 + body.length + 1) / 512) * 512;
	const header = new Uint8Array(size);
	header.set([0x43, 0x47, 0x53, 0x4c, version, 0, size & 0xff, size >> 8]);
	header.set(body, 8);
	return header;
}

/**
 * Builds a record for a test.
 *
 * @param id The stream id.
 * @param payload The payload bytes.
 * @returns The framed record.
 */
export function buildRecord(id: number, payload: number[]): Uint8Array {
	const covered = new Uint8Array([id, ...payload]);
	return new Uint8Array([0xa5, ...covered, crc8(covered)]);
}

/**
 * Joins blocks of bytes.
 *
 * @param parts The blocks.
 * @returns The bytes of all the blocks, in order.
 */
export function concat(...parts: Uint8Array[]): Uint8Array {
	const joined = new Uint8Array(parts.reduce((sum, part) => sum + part.length, 0));
	let offset = 0;
	for (const part of parts) {
		joined.set(part, offset);
		offset += part.length;
	}
	return joined;
}

/**
 * Writes a little-endian u32.
 *
 * @param value The value.
 * @returns Its four bytes.
 */
export function u32(value: number): number[] {
	return [value & 0xff, (value >>> 8) & 0xff, (value >>> 16) & 0xff, (value >>> 24) & 0xff];
}
