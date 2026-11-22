#include "mpu6050_driver.h"

#include <Arduino.h>

namespace {

constexpr uint8_t kRegSmplrtDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelConfig2 = 0x1D;  // MPU6500 only.
constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegWhoAmI = 0x75;

constexpr uint8_t kWhoAmIMpu6050 = 0x68;
constexpr uint8_t kWhoAmIMpu6500 = 0x70;
constexpr uint8_t kDeviceReset = 0x80;
constexpr uint8_t kClockPllGyroX = 0x01;
constexpr uint32_t kResetDelayMs = 100;

}  // namespace

bool Mpu6050Driver::begin() {
	uint8_t who_am_i = 0;
	if (!device_.readRegisters(kRegWhoAmI, &who_am_i, 1)) return false;
	if (who_am_i != kWhoAmIMpu6050 && who_am_i != kWhoAmIMpu6500) return false;

	if (!device_.writeRegister(kRegPwrMgmt1, kDeviceReset)) return false;
	delay(kResetDelayMs);

	const uint8_t accel_bits = static_cast<uint8_t>(config_.accel_range) << 3;
	const uint8_t gyro_bits = static_cast<uint8_t>(config_.gyro_range) << 3;
	const bool configured = device_.writeRegister(kRegPwrMgmt1, kClockPllGyroX) &&
	                        device_.writeRegister(kRegSmplrtDiv, 0) &&
	                        device_.writeRegister(kRegConfig, config_.dlpf_cfg) &&
	                        device_.writeRegister(kRegGyroConfig, gyro_bits) &&
	                        device_.writeRegister(kRegAccelConfig, accel_bits);
	if (!configured) return false;

	// CONFIG only filters the MPU6500's gyro. Its accel has its own filter, which resets to 460 Hz.
	if (who_am_i == kWhoAmIMpu6500) return device_.writeRegister(kRegAccelConfig2, config_.dlpf_cfg);
	return true;
}

bool Mpu6050Driver::read(ImuRaw& raw) {
	uint8_t data[mpu6050::kRawDataSize];
	if (!device_.readRegisters(kRegAccelXoutH, data, sizeof(data))) return false;
	raw = mpu6050::parseRaw(data);
	return true;
}
