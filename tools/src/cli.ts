#!/usr/bin/env node
import { createReadStream, mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { parseArgs } from "node:util";

import { SiConverter } from "./convert.ts";
import { LogDecoder, LogFormatError, olderVersionNote, type DecodedRecord, type LogHeader } from "./decoder.ts";
import { csvHeader, csvLine, formatLine } from "./format.ts";

const USAGE = `Usage: cgs decode [FILE] [--out DIR]

Decodes a CGS log. Without FILE, or with -, it reads from stdin, so it can follow a live board.

Without --out, it prints one line per record. With --out, it writes one CSV file per stream to DIR.
A summary goes to stderr when the log ends.`;

function printSummary(decoder: LogDecoder): void {
	for (const { name, records, firstUs, lastUs, maxGapUs } of decoder.summaries()) {
		const seconds = ((lastUs - firstUs) / 1e6).toFixed(3);
		console.error(`${name}: ${records} records in ${seconds} s, longest gap ${(maxGapUs / 1000).toFixed(1)} ms`);
	}
	console.error(`discarded bytes: ${decoder.discardedBytes}, incomplete tail bytes: ${decoder.incompleteTailBytes}`);
}

function warnIfOlderVersion(header: LogHeader): void {
	const note = olderVersionNote(header.formatVersion);
	if (!note) return;
	console.error(`cgs: warning: this log has ${note}. Its values may be wrong.`);
	console.error("For an exact reading, use the decoder of the commit in its header.");
}

function writeCsvFiles(directory: string, header: LogHeader, lines: Map<string, string[]>): void {
	mkdirSync(directory, { recursive: true });
	for (const stream of header.streams) {
		const body = lines.get(stream.name) ?? [];
		writeFileSync(join(directory, `${stream.name}.csv`), [csvHeader(header, stream), ...body, ""].join("\n"));
	}
}

async function decode(file: string | undefined, outDir: string | undefined): Promise<void> {
	const input = file && file !== "-" ? createReadStream(file) : process.stdin;
	const decoder = new LogDecoder();
	const converter = new SiConverter();
	const csvLines = new Map<string, string[]>();

	const handle = (record: DecodedRecord, header: LogHeader): void => {
		const si = converter.convert(record);
		if (outDir === undefined) {
			process.stdout.write(`${formatLine(header, record, si)}\n`);
			return;
		}
		const lines = csvLines.get(record.stream.name) ?? [];
		lines.push(csvLine(header, record, si));
		csvLines.set(record.stream.name, lines);
	};

	const finish = (): void => {
		decoder.finish();
		if (outDir !== undefined && decoder.header) writeCsvFiles(outDir, decoder.header, csvLines);
		printSummary(decoder);
	};

	// Ctrl-C ends a live log: stop reading and finish normally, with what arrived so far.
	process.once("SIGINT", () => {
		if (decoder.header) finish();
		process.exit(0);
	});

	let versionChecked = false;
	for await (const chunk of input) {
		const records = decoder.push(chunk as Uint8Array);
		// Before the records, so that it shows even if the reading is interrupted.
		if (decoder.header && !versionChecked) {
			versionChecked = true;
			warnIfOlderVersion(decoder.header);
		}
		for (const record of records) handle(record, decoder.header as LogHeader);
	}
	finish();
}

async function main(): Promise<void> {
	// A reader such as head can close the pipe at any time, and that is not an error.
	process.stdout.on("error", (error: NodeJS.ErrnoException) => {
		if (error.code === "EPIPE") process.exit(0);
		throw error;
	});

	const { values, positionals } = parseArgs({
		allowPositionals: true,
		options: { out: { type: "string" }, help: { type: "boolean", short: "h" } },
	});
	const [command, file, ...rest] = positionals;
	if (values.help || command !== "decode" || rest.length > 0) {
		console.error(USAGE);
		process.exit(values.help ? 0 : 2);
	}
	await decode(file, values.out);
}

main().catch((error: unknown) => {
	if (error instanceof LogFormatError) {
		console.error(`cgs: ${error.message}`);
		console.error("If this is a live board, restart it with the decoder already running: it sends the header once.");
		process.exit(1);
	}
	console.error(error);
	process.exit(1);
});
