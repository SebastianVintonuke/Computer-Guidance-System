#pragma once

#include "sensors/types.h"

/// Pure MPU6050 model: decodes register bytes and converts raw counts to SI units.
///
/// Spec: log-format/sensors/mpu6050.md
namespace mpu6050 {

constexpr uint8_t kRawDataSize = 14;  // Registers 0x3B-0x48, including temperature.

/// Accelerometer full-scale range. Enum values are the register field values.
enum class AccelRange : uint8_t { G2 = 0, G4 = 1, G8 = 2, G16 = 3 };

/// Gyroscope full-scale range. Enum values are the register field values.
enum class GyroRange : uint8_t { Dps250 = 0, Dps500 = 1, Dps1000 = 2, Dps2000 = 3 };

/// Settings the driver applies to the sensor.
struct Config {
		AccelRange accel_range = AccelRange::G16;
		GyroRange gyro_range = GyroRange::Dps2000;
		/// Digital low-pass filter setting, from 0 to 6.
		uint8_t dlpf_cfg = 3;
};

/// Gyro zero-rate offset in raw counts, measured at rest.
struct GyroBias {
		int16_t gx = 0, gy = 0, gz = 0;
};

/// Decodes a sample, ignoring the temperature bytes.
///
/// @param data Bytes read from registers 0x3B-0x48.
/// @return The accelerometer and gyroscope values in raw counts.
ImuRaw parseRaw(const uint8_t data[kRawDataSize]);

/// Converts a raw sample to SI units.
///
/// @param raw Sample to convert.
/// @param config Settings the sensor had when the sample was taken.
/// @param bias Gyro offset to subtract. Defaults to none.
/// @return The acceleration in m/s^2 and the angular velocity in rad/s, in the sensor frame.
ImuSample toSi(const ImuRaw& raw, const Config& config, const GyroBias& bias = GyroBias{});

/// Converts a gyro offset measured in SI units to raw counts.
///
/// @param gx_rad_s Offset of the x axis in rad/s.
/// @param gy_rad_s Offset of the y axis in rad/s.
/// @param gz_rad_s Offset of the z axis in rad/s.
/// @param config Settings the sensor has.
/// @return The offset rounded to raw counts.
GyroBias gyroBiasFromSi(float gx_rad_s, float gy_rad_s, float gz_rad_s, const Config& config);

/// Checks whether any axis reached the limit of its range.
///
/// @param raw Sample to check.
/// @return true if any axis is at the limit, so the real value may be larger. false otherwise.
bool isSaturated(const ImuRaw& raw);

}  // namespace mpu6050
