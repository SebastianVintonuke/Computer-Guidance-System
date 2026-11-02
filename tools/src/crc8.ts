import { CONSTANTS } from "./generated_constants.ts";

/**
 * Computes the CRC-8/SMBUS of a block of bytes: polynomial 0x07, initial value 0x00, no reflection and
 * no final XOR.
 *
 * @param data Bytes to process.
 * @returns The CRC.
 */
export function crc8(data: Uint8Array): number {
	let crc = 0;
	for (const byte of data) {
		crc ^= byte;
		for (let bit = 0; bit < 8; bit++) {
			crc = crc & 0x80 ? ((crc << 1) ^ CONSTANTS.log_format.crc8_polynomial) & 0xff : (crc << 1) & 0xff;
		}
	}
	return crc;
}
