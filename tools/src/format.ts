import { siColumnsFor } from "./convert.ts";
import type { DecodedRecord, LogHeader, Stream } from "./decoder.ts";

/** Decimals of the SI values: enough for the sensors' resolution. */
const SI_DECIMALS = 4;

function enumLabels(header: LogHeader, stream: Stream, field: string): string[] | undefined {
	const enumName = stream.enums?.[field];
	const enums = header.json.enums as Record<string, string[]> | undefined;
	return enumName ? enums?.[enumName] : undefined;
}

/**
 * Looks up the label of an enum field.
 *
 * @param header The log header.
 * @param stream The stream of the field.
 * @param field Name of the field.
 * @param value Raw value of the field.
 * @returns The label, or undefined if the field is not an enum or the value has no label.
 */
export function enumLabel(header: LogHeader, stream: Stream, field: string, value: number): string | undefined {
	return enumLabels(header, stream, field)?.[value];
}

function formatRawValue(header: LogHeader, stream: Stream, field: string, value: number): string {
	const label = enumLabel(header, stream, field, value);
	if (label !== undefined) return label;

	const bits = stream.bits?.[field];
	if (bits) return bits.filter((_, i) => value & (1 << i)).join(",") || "none";

	return String(value);
}

/**
 * Writes a record as one line of text: its time in seconds, its stream, its raw values with enums and
 * bits by name, and its SI values.
 *
 * @param header The log header.
 * @param record The record.
 * @param si The SI values of the record.
 * @returns The line, without a newline.
 */
export function formatLine(header: LogHeader, record: DecodedRecord, si: Record<string, number>): string {
	const { stream, values, tUs } = record;
	const parts = [(tUs / 1e6).toFixed(6), stream.name];

	for (const { name } of stream.fields) {
		if (name !== "t") parts.push(`${name}=${formatRawValue(header, stream, name, values[name] ?? 0)}`);
	}

	const siParts = siColumnsFor(stream.model).flatMap((column) => {
		const value = si[column];
		if (value === undefined) return [];
		return `${column}=${column === "saturated" ? value : value.toFixed(SI_DECIMALS)}`;
	});
	if (siParts.length > 0) parts.push("|", ...siParts);

	return parts.join(" ");
}

/**
 * Writes the columns of a stream's CSV file.
 *
 * @param header The log header.
 * @param stream The stream.
 * @returns The header line, without a newline.
 */
export function csvHeader(header: LogHeader, stream: Stream): string {
	const columns = ["t_us"];
	for (const { name } of stream.fields) {
		if (name === "t") continue;
		columns.push(name);
		if (enumLabels(header, stream, name)) columns.push(`${name}_label`);
	}
	return [...columns, ...siColumnsFor(stream.model)].join(",");
}

/**
 * Writes a record as a line of its stream's CSV file.
 *
 * @param header The log header.
 * @param record The record.
 * @param si The SI values of the record.
 * @returns The line, without a newline. A value the record does not have is left empty.
 */
export function csvLine(header: LogHeader, record: DecodedRecord, si: Record<string, number>): string {
	const { stream, values, tUs } = record;
	const cells: (string | number)[] = [tUs];
	for (const { name } of stream.fields) {
		if (name === "t") continue;
		const value = values[name] ?? 0;
		cells.push(value);
		if (enumLabels(header, stream, name)) cells.push(enumLabel(header, stream, name, value) ?? "");
	}
	for (const column of siColumnsFor(stream.model)) cells.push(si[column] ?? "");
	return cells.join(",");
}
