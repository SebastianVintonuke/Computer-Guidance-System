import { crc8 } from "./crc8.ts";
import { CONSTANTS } from "./generated_constants.ts";

/** The format version this decoder reads safely. An older one is read as well as possible. */
export const SUPPORTED_VERSION: number = CONSTANTS.log_format.format_version;

const { preamble_size: PREAMBLE_SIZE, sector_size: SECTOR_SIZE, sync_byte: SYNC_BYTE } = CONSTANTS.log_format;
const MAGIC = new TextEncoder().encode(CONSTANTS.log_format.magic);
const VERSION_OFFSET = MAGIC.length;
const HEADER_SIZE_OFFSET = VERSION_OFFSET + 2;
const WRAP_US = 2 ** 32;

const TYPE_SIZES: Record<string, number> = { u8: 1, i8: 1, u16: 2, i16: 2, u32: 4, i32: 4, f32: 4 };

/** One field of a stream's payload. */
export interface Field {
	name: string;
	type: string;
}

/** A stream as its descriptor declares it, plus its parsed fields. Unknown keys are kept. */
export interface Stream {
	id: number;
	name: string;
	fields: Field[];
	payloadSize: number;
	model?: string;
	config?: Record<string, unknown>;
	calib?: Record<string, unknown>;
	mount?: string;
	enums?: Record<string, string>;
	bits?: Record<string, string[]>;
}

/** The file header: its preamble, its streams and the whole JSON object. */
export interface LogHeader {
	formatVersion: number;
	headerSize: number;
	streams: Stream[];
	json: Record<string, unknown>;
}

/** One valid record. */
export interface DecodedRecord {
	stream: Stream;
	/** The raw values, by field name. */
	values: Record<string, number>;
	/** The field t with its wrap-arounds undone, in µs. */
	tUs: number;
}

/** What was seen of one stream so far. */
export interface StreamSummary {
	name: string;
	records: number;
	firstUs: number;
	lastUs: number;
	maxGapUs: number;
}

/** Thrown when the data cannot be a log this decoder understands. */
export class LogFormatError extends Error {}

/**
 * Tells how a log's version compares with this decoder's.
 *
 * @param formatVersion The version in the log's header.
 * @returns The description to show, or undefined if the decoder can read that version safely.
 */
export function olderVersionNote(formatVersion: number): string | undefined {
	if (formatVersion >= SUPPORTED_VERSION) return undefined;
	return `format version ${formatVersion}, older than the supported ${SUPPORTED_VERSION}`;
}

function parseFields(text: string, streamName: string): Field[] {
	const fields = text.split(",").map((part) => {
		const [name, type] = part.split(":");
		if (!name || !type || !/^[a-z0-9_]+$/.test(name) || !(type in TYPE_SIZES)) {
			throw new LogFormatError(`stream ${streamName}: invalid field "${part}"`);
		}
		return { name, type };
	});
	const first = fields[0];
	if (first?.name !== "t" || first.type !== "u32") {
		throw new LogFormatError(`stream ${streamName}: the first field must be t:u32`);
	}
	return fields;
}

function parseStreams(json: Record<string, unknown>): Stream[] {
	if (!Array.isArray(json.streams)) throw new LogFormatError("the header has no stream list");

	const ids = new Set<number>();
	return json.streams.map((descriptor: Record<string, unknown>) => {
		const { id, name, fields } = descriptor;
		if (typeof id !== "number" || id < 1 || id > 254 || ids.has(id)) {
			throw new LogFormatError(`invalid or repeated stream id: ${String(id)}`);
		}
		if (typeof name !== "string" || typeof fields !== "string") {
			throw new LogFormatError(`stream ${id}: name and fields are required`);
		}
		ids.add(id);
		const parsed = parseFields(fields, name);
		const payloadSize = parsed.reduce((sum, field) => sum + (TYPE_SIZES[field.type] ?? 0), 0);
		return { ...descriptor, id, name, fields: parsed, payloadSize } as Stream;
	});
}

function readField(view: DataView, offset: number, type: string): number {
	switch (type) {
		case "u8":
			return view.getUint8(offset);
		case "i8":
			return view.getInt8(offset);
		case "u16":
			return view.getUint16(offset, true);
		case "i16":
			return view.getInt16(offset, true);
		case "u32":
			return view.getUint32(offset, true);
		case "i32":
			return view.getInt32(offset, true);
		default:
			return view.getFloat32(offset, true);
	}
}

/**
 * Decodes a log as it arrives, from a file or from a live stream, following section 7 of
 * log-format/SPEC.md. It works the same however the bytes are split into chunks.
 */
export class LogDecoder {
	/** The header, once it has arrived. */
	header: LogHeader | undefined;
	/** Bytes skipped while looking for valid records. */
	discardedBytes = 0;
	/** Bytes of an incomplete record at the end, known after finish(). */
	incompleteTailBytes = 0;

	#buffer = new Uint8Array(0);
	#position = 0;
	#streams = new Map<number, Stream>();
	#summaries = new Map<number, StreamSummary>();
	#lastRawT = new Map<number, number>();
	#wrapUs = new Map<number, number>();

	/**
	 * Feeds more bytes of the log.
	 *
	 * @param chunk The next bytes.
	 * @returns The records completed by these bytes, in order.
	 * @throws LogFormatError if the data does not start with a header this decoder understands.
	 */
	push(chunk: Uint8Array): DecodedRecord[] {
		this.#append(chunk);
		if (!this.header && !this.#readHeader()) return [];

		const records: DecodedRecord[] = [];
		while (this.#position < this.#buffer.length) {
			if (this.#buffer[this.#position] !== SYNC_BYTE) {
				this.#discardOne();
				continue;
			}
			const available = this.#buffer.length - this.#position;
			if (available < 2) break;

			const stream = this.#streams.get(this.#buffer[this.#position + 1] ?? 0);
			if (!stream) {
				this.#discardOne();
				continue;
			}
			const recordSize = 2 + stream.payloadSize + 1;
			if (available < recordSize) break;

			const start = this.#position;
			const crc = crc8(this.#buffer.subarray(start + 1, start + recordSize - 1));
			if (crc !== this.#buffer[start + recordSize - 1]) {
				this.#discardOne();
				continue;
			}
			records.push(this.#readRecord(stream, start + 2));
			this.#position += recordSize;
		}
		return records;
	}

	/**
	 * Marks the end of the log. What is left is an incomplete record, as after a power cut.
	 *
	 * @throws LogFormatError if the log ended before its header was complete.
	 */
	finish(): void {
		if (!this.header) throw new LogFormatError("the log ended before its header was complete");
		this.incompleteTailBytes = this.#buffer.length - this.#position;
	}

	/** @returns What was seen of each stream that has records, in the order of the header. */
	summaries(): StreamSummary[] {
		return (this.header?.streams ?? []).flatMap((stream) => this.#summaries.get(stream.id) ?? []);
	}

	#append(chunk: Uint8Array): void {
		const pending = this.#buffer.subarray(this.#position);
		const merged = new Uint8Array(pending.length + chunk.length);
		merged.set(pending);
		merged.set(chunk, pending.length);
		this.#buffer = merged;
		this.#position = 0;
	}

	#discardOne(): void {
		this.discardedBytes++;
		this.#position++;
	}

	#readHeader(): boolean {
		const buffer = this.#buffer;
		for (let i = 0; i < Math.min(MAGIC.length, buffer.length); i++) {
			if (buffer[i] !== MAGIC[i]) {
				throw new LogFormatError("the data does not start with the CGSL header");
			}
		}
		if (buffer.length < PREAMBLE_SIZE) return false;

		const view = new DataView(buffer.buffer, buffer.byteOffset, buffer.length);
		const formatVersion = view.getUint16(VERSION_OFFSET, true);
		const headerSize = view.getUint16(HEADER_SIZE_OFFSET, true);
		if (formatVersion > SUPPORTED_VERSION) {
			throw new LogFormatError(`format version ${formatVersion} is newer than the supported ${SUPPORTED_VERSION}`);
		}

		try {
			return this.#readHeaderBody(formatVersion, headerSize);
		} catch (error) {
			const note = olderVersionNote(formatVersion);
			if (error instanceof LogFormatError && note) throw new LogFormatError(`${error.message} (${note})`);
			throw error;
		}
	}

	#readHeaderBody(formatVersion: number, headerSize: number): boolean {
		const buffer = this.#buffer;
		if (headerSize < PREAMBLE_SIZE || headerSize % SECTOR_SIZE !== 0) {
			throw new LogFormatError(`invalid header size: ${headerSize}`);
		}
		if (buffer.length < headerSize) return false;

		const body = buffer.subarray(PREAMBLE_SIZE, headerSize);
		const end = body.indexOf(0);
		let json: Record<string, unknown>;
		try {
			json = JSON.parse(new TextDecoder().decode(end < 0 ? body : body.subarray(0, end)));
		} catch (error) {
			throw new LogFormatError(`the header JSON is invalid: ${String(error)}`);
		}

		const streams = parseStreams(json);
		for (const stream of streams) this.#streams.set(stream.id, stream);
		this.header = { formatVersion, headerSize, streams, json };
		this.#position = headerSize;
		return true;
	}

	#readRecord(stream: Stream, payloadStart: number): DecodedRecord {
		const view = new DataView(this.#buffer.buffer, this.#buffer.byteOffset, this.#buffer.length);
		const values: Record<string, number> = {};
		let offset = payloadStart;
		for (const field of stream.fields) {
			values[field.name] = readField(view, offset, field.type);
			offset += TYPE_SIZES[field.type] ?? 0;
		}
		const tUs = this.#unwrap(stream.id, values.t ?? 0);
		this.#summarize(stream, tUs);
		return { stream, values, tUs };
	}

	#unwrap(streamId: number, rawT: number): number {
		const last = this.#lastRawT.get(streamId);
		let wrap = this.#wrapUs.get(streamId) ?? 0;
		if (last !== undefined && last - rawT > 2 ** 31) wrap += WRAP_US;
		this.#lastRawT.set(streamId, rawT);
		this.#wrapUs.set(streamId, wrap);
		return rawT + wrap;
	}

	#summarize(stream: Stream, tUs: number): void {
		const summary = this.#summaries.get(stream.id);
		if (!summary) {
			this.#summaries.set(stream.id, { name: stream.name, records: 1, firstUs: tUs, lastUs: tUs, maxGapUs: 0 });
			return;
		}
		summary.records++;
		summary.maxGapUs = Math.max(summary.maxGapUs, tUs - summary.lastUs);
		summary.lastUs = tUs;
	}
}
