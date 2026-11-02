import type { DecodedRecord } from "./decoder.ts";
import { baroToSi } from "./models/bmp280.ts";
import { imuToSi, type GyroBias } from "./models/mpu6050.ts";

/** The SI columns each sensor model adds, in order. */
const SI_COLUMNS: Record<string, string[]> = {
	MPU6050: ["ax_ms2", "ay_ms2", "az_ms2", "gx_rads", "gy_rads", "gz_rads", "a_g", "saturated"],
	BMP280: ["p_pa", "t_c", "alt_m"],
};

/**
 * Looks up the SI columns of a sensor model.
 *
 * @param model The stream's model, if it has one.
 * @returns The column names. Empty for an unknown model, whose stream stays raw.
 */
export function siColumnsFor(model: string | undefined): string[] {
	return (model && SI_COLUMNS[model]) || [];
}

/**
 * Converts records to SI units, in the order they were logged. The latest record of the calib stream
 * gives the gyro bias and the reference pressure of the samples after it.
 */
export class SiConverter {
	#bias: GyroBias | undefined;
	#p0Pa: number | undefined;

	/**
	 * Converts one record.
	 *
	 * @param record The record, which must come after the ones already converted.
	 * @returns The SI values by column, empty if the record has no conversion.
	 */
	convert(record: DecodedRecord): Record<string, number> {
		const { stream, values } = record;
		if (stream.name === "calib") {
			this.#bias = {
				gx_bias: values.gx_bias ?? 0,
				gy_bias: values.gy_bias ?? 0,
				gz_bias: values.gz_bias ?? 0,
			};
			this.#p0Pa = values.p0_pa;
		}

		const si =
			stream.model === "MPU6050"
				? imuToSi(values, stream.config, stream.mount, this.#bias)
				: stream.model === "BMP280"
					? baroToSi(values, stream.calib, this.#p0Pa)
					: undefined;
		return { ...si };
	}
}
