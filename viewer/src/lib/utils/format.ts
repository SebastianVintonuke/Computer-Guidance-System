/** Writes a number with a decimal comma */
export function formatNumber(value: number, decimals: number): string {
	return value.toFixed(decimals).replace('.', ',');
}

/** Writes a time of the log in seconds, with its unit */
export function formatSeconds(timeUs: number, decimals: number = 2): string {
	return `${formatNumber(timeUs / 1e6, decimals)} s`;
}
