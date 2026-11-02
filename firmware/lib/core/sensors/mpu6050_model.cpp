#include "sensors/mpu6050_model.h"

#include <math.h>

namespace mpu6050 {
namespace {

constexpr float kStandardGravity = 9.80665f;
constexpr float kDegToRad = 3.14159265f / 180.0f;
constexpr float kAccelLsbPerG[] = {16384.0f, 8192.0f, 4096.0f, 2048.0f};
constexpr float kGyroLsbPerDps[] = {131.0f, 65.5f, 32.8f, 16.4f};

int16_t bigEndian16(const uint8_t* data) {
	return static_cast<int16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
}

bool isAtLimit(int16_t value) { return value == INT16_MAX || value == INT16_MIN; }

}  // namespace

ImuRaw parseRaw(const uint8_t data[kRawDataSize]) {
	ImuRaw raw;
	raw.ax = bigEndian16(data + 0);
	raw.ay = bigEndian16(data + 2);
	raw.az = bigEndian16(data + 4);
	raw.gx = bigEndian16(data + 8);
	raw.gy = bigEndian16(data + 10);
	raw.gz = bigEndian16(data + 12);
	return raw;
}

ImuSample toSi(const ImuRaw& raw, const Config& config, const GyroBias& bias) {
	const float accel_scale = kStandardGravity / kAccelLsbPerG[static_cast<uint8_t>(config.accel_range)];
	const float gyro_scale = kDegToRad / kGyroLsbPerDps[static_cast<uint8_t>(config.gyro_range)];

	ImuSample sample;
	sample.ax = raw.ax * accel_scale;
	sample.ay = raw.ay * accel_scale;
	sample.az = raw.az * accel_scale;
	sample.gx = (static_cast<int32_t>(raw.gx) - bias.gx) * gyro_scale;
	sample.gy = (static_cast<int32_t>(raw.gy) - bias.gy) * gyro_scale;
	sample.gz = (static_cast<int32_t>(raw.gz) - bias.gz) * gyro_scale;
	return sample;
}

GyroBias gyroBiasFromSi(float gx_rad_s, float gy_rad_s, float gz_rad_s, const Config& config) {
	const float counts_per_rad_s = kGyroLsbPerDps[static_cast<uint8_t>(config.gyro_range)] / kDegToRad;

	GyroBias bias;
	bias.gx = static_cast<int16_t>(lroundf(gx_rad_s * counts_per_rad_s));
	bias.gy = static_cast<int16_t>(lroundf(gy_rad_s * counts_per_rad_s));
	bias.gz = static_cast<int16_t>(lroundf(gz_rad_s * counts_per_rad_s));
	return bias;
}

bool isSaturated(const ImuRaw& raw) {
	return isAtLimit(raw.ax) || isAtLimit(raw.ay) || isAtLimit(raw.az) || isAtLimit(raw.gx) ||
	       isAtLimit(raw.gy) || isAtLimit(raw.gz);
}

}  // namespace mpu6050
