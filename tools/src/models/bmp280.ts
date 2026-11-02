import { CONSTANTS } from "../generated_constants.ts";

const SKIPPED_MEASUREMENT = CONSTANTS.sensors.bmp280_skipped_measurement;

/** Measurement in SI units. */
export interface BaroSi {
	p_pa: number;
	t_c: number;
	/** Altitude above the launch point. Only present once the reference pressure is known. */
	alt_m?: number;
}

/**
 * Computes the barometric altitude. Spec: log-format/sensors/bmp280.md
 *
 * @param pressurePa Measured pressure in Pa.
 * @param p0Pa Pressure at the reference point in Pa.
 * @returns The altitude above the reference point in m.
 */
export function altitudeM(pressurePa: number, p0Pa: number): number {
	const { barometric_scale_m: scaleM, barometric_exponent_divisor: divisor } = CONSTANTS.physics;
	return scaleM * (1 - (pressurePa / p0Pa) ** (1 / divisor));
}

/**
 * Applies the datasheet's floating point compensation. Spec: log-format/sensors/bmp280.md
 *
 * @param pRaw Raw pressure.
 * @param tRaw Raw temperature.
 * @param t The coefficients dig_T1-3.
 * @param p The coefficients dig_P1-9.
 * @returns The pressure in Pa, the temperature in °C and t_fine.
 */
export function compensate(
	pRaw: number,
	tRaw: number,
	t: number[],
	p: number[],
): { pPa: number; tC: number; tFine: number } {
	const [t1 = 0, t2 = 0, t3 = 0] = t;
	const [p1 = 0, p2 = 0, p3 = 0, p4 = 0, p5 = 0, p6 = 0, p7 = 0, p8 = 0, p9 = 0] = p;

	const tVar1 = (tRaw / 16384 - t1 / 1024) * t2;
	const tVar2 = (tRaw / 131072 - t1 / 8192) ** 2 * t3;
	const tFine = Math.trunc(tVar1 + tVar2);
	const tC = (tVar1 + tVar2) / 5120;

	let var1 = tFine / 2 - 64000;
	let var2 = (var1 * var1 * p6) / 32768;
	var2 = var2 + var1 * p5 * 2;
	var2 = var2 / 4 + p4 * 65536;
	var1 = ((p3 * var1 * var1) / 524288 + p2 * var1) / 524288;
	var1 = (1 + var1 / 32768) * p1;
	if (var1 === 0) return { pPa: 0, tC, tFine };

	let pressure = 1048576 - pRaw;
	pressure = ((pressure - var2 / 4096) * 6250) / var1;
	var1 = (p9 * pressure * pressure) / 2147483648;
	var2 = (pressure * p8) / 32768;
	return { pPa: pressure + (var1 + var2 + p7) / 16, tC, tFine };
}

/**
 * Converts a raw measurement to SI units.
 *
 * @param raw Raw values, by field name.
 * @param calib The stream's calib.
 * @param p0Pa Reference pressure from the calib stream, if there is one yet.
 * @returns The measurement, or undefined if it was skipped or the calib cannot be used.
 */
export function baroToSi(
	raw: Record<string, number>,
	calib: Record<string, unknown> | undefined,
	p0Pa?: number,
): BaroSi | undefined {
	const { p_raw: pRaw, t_raw: tRaw } = raw;
	if (pRaw === undefined || tRaw === undefined || pRaw === SKIPPED_MEASUREMENT || tRaw === SKIPPED_MEASUREMENT) {
		return undefined;
	}
	if (!Array.isArray(calib?.T) || !Array.isArray(calib?.P)) return undefined;

	const { pPa, tC } = compensate(pRaw, tRaw, calib.T as number[], calib.P as number[]);
	const si: BaroSi = { p_pa: pPa, t_c: tC };
	if (p0Pa !== undefined) si.alt_m = altitudeM(pPa, p0Pa);
	return si;
}
