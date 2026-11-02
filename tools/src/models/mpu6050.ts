import { CONSTANTS } from "../generated_constants.ts";

const { sensors, physics } = CONSTANTS;
const STANDARD_GRAVITY = physics.standard_gravity_ms2;
const SATURATED_HIGH = 32767;
const SATURATED_LOW = -32768;
const ACCEL_LSB_PER_G = lsbByFullScale(sensors.mpu6050_accel_fs_g, sensors.mpu6050_accel_lsb_per_g);
const GYRO_LSB_PER_DPS = lsbByFullScale(sensors.mpu6050_gyro_fs_dps, sensors.mpu6050_gyro_lsb_per_dps);
const AXES = ["X", "Y", "Z"];

function lsbByFullScale(fullScales: readonly number[], lsbs: readonly number[]): Record<number, number> {
	return Object.fromEntries(fullScales.map((fullScale, i) => [fullScale, lsbs[i] ?? 0]));
}

/** Gyro offset in raw counts, from the calib stream. */
export interface GyroBias {
	gx_bias: number;
	gy_bias: number;
	gz_bias: number;
}

/** Sample in SI units, in the body frame. */
export interface ImuSi {
	ax_ms2: number;
	ay_ms2: number;
	az_ms2: number;
	gx_rads: number;
	gy_rads: number;
	gz_rads: number;
	/** The norm of the acceleration in g. It does not depend on the mount, and it is about 1 at rest. */
	a_g: number;
	/** 1 if any axis is at the limit of its range, so the real value may be larger. 0 otherwise. */
	saturated: number;
}

/** One body axis: which sensor axis it takes, and with what sign. */
interface MountAxis {
	sensorAxis: number;
	sign: number;
}

/**
 * Reads a mount as in section 4.2 of the spec.
 *
 * @param mount Three signed axes, one per body axis, such as "+Z-Y+X".
 * @returns The three body axes, or undefined if it is malformed.
 */
export function parseMount(mount: string): MountAxis[] | undefined {
	if (!/^([+-][XYZ]){3}$/.test(mount)) return undefined;
	const axes = [0, 2, 4].map((i) => ({
		sensorAxis: AXES.indexOf(mount.charAt(i + 1)),
		sign: mount.charAt(i) === "-" ? -1 : 1,
	}));
	return new Set(axes.map((axis) => axis.sensorAxis)).size === 3 ? axes : undefined;
}

function applyMount(sensor: number[], mount: MountAxis[]): number[] {
	return mount.map(({ sensorAxis, sign }) => sign * (sensor[sensorAxis] ?? 0));
}

/**
 * Converts a raw sample to SI units. Spec: log-format/sensors/mpu6050.md
 *
 * @param raw Raw values, by field name.
 * @param config The stream's config.
 * @param mount The stream's mount. Defaults to the identity.
 * @param bias Gyro offset to subtract. Defaults to none.
 * @returns The sample, or undefined if the config or the mount cannot be used.
 */
export function imuToSi(
	raw: Record<string, number>,
	config: Record<string, unknown> | undefined,
	mount = "+X+Y+Z",
	bias?: GyroBias,
): ImuSi | undefined {
	const accelLsb = ACCEL_LSB_PER_G[Number(config?.accel_fs_g)];
	const gyroLsb = GYRO_LSB_PER_DPS[Number(config?.gyro_fs_dps)];
	const axes = parseMount(mount);
	if (accelLsb === undefined || gyroLsb === undefined || !axes) return undefined;

	const rawAccel = [raw.ax ?? 0, raw.ay ?? 0, raw.az ?? 0];
	const rawGyro = [raw.gx ?? 0, raw.gy ?? 0, raw.gz ?? 0];
	const biasCounts = [bias?.gx_bias ?? 0, bias?.gy_bias ?? 0, bias?.gz_bias ?? 0];

	const accel = rawAccel.map((value) => (value / accelLsb) * STANDARD_GRAVITY);
	const gyro = rawGyro.map((value, i) => (((value - (biasCounts[i] ?? 0)) / gyroLsb) * Math.PI) / 180);
	const [ax = 0, ay = 0, az = 0] = applyMount(accel, axes);
	const [gx = 0, gy = 0, gz = 0] = applyMount(gyro, axes);

	const saturated = [...rawAccel, ...rawGyro].some((value) => value === SATURATED_HIGH || value === SATURATED_LOW);
	return {
		ax_ms2: ax,
		ay_ms2: ay,
		az_ms2: az,
		gx_rads: gx,
		gy_rads: gy,
		gz_rads: gz,
		a_g: Math.hypot(ax, ay, az) / STANDARD_GRAVITY,
		saturated: saturated ? 1 : 0,
	};
}
