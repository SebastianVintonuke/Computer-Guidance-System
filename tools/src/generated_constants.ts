// Generated from shared/constants.jsonc. Do not edit: run python3 shared/generate_constants.py

export const CONSTANTS = {
	"log_format": {
		"magic": "CGSL",
		"format_version": 1,
		"preamble_size": 8,
		"sector_size": 512,
		"sync_byte": 165,
		"crc8_polynomial": 7
	},
	"sensors": {
		"mpu6050_accel_fs_g": [
			2,
			4,
			8,
			16
		],
		"mpu6050_accel_lsb_per_g": [
			16384.0,
			8192.0,
			4096.0,
			2048.0
		],
		"mpu6050_gyro_fs_dps": [
			250,
			500,
			1000,
			2000
		],
		"mpu6050_gyro_lsb_per_dps": [
			131.0,
			65.5,
			32.8,
			16.4
		],
		"bmp280_skipped_measurement": 524288
	},
	"physics": {
		"standard_gravity_ms2": 9.80665,
		"barometric_scale_m": 44330.0,
		"barometric_exponent_divisor": 5.255
	}
} as const;
