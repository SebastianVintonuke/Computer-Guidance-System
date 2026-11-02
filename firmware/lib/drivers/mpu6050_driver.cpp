#include "mpu6050_driver.h"

#include <Arduino.h>

namespace {

constexpr uint8_t kRegSmplrtDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegWhoAmI = 0x75;

constexpr uint8_t kWhoAmIValue = 0x68;
constexpr uint8_t kDeviceReset = 0x80;
constexpr uint8_t kClockPllGyroX = 0x01;
constexpr uint32_t kResetDelayMs = 100;

}  // namespace

bool Mpu6050Driver::begin() {
	uint8_t who_am_i = 0;
	if (!device_.readRegisters(kRegWhoAmI, &who_am_i, 1) || who_am_i != kWhoAmIValue) return false;

	if (!device_.writeRegister(kRegPwrMgmt1, kDeviceReset)) return false;
	delay(kResetDelayMs);

	const uint8_t accel_bits = static_cast<uint8_t>(config_.accel_range) << 3;
	const uint8_t gyro_bits = static_cast<uint8_t>(config_.gyro_range) << 3;
	return device_.writeRegister(kRegPwrMgmt1, kClockPllGyroX) && device_.writeRegister(kRegSmplrtDiv, 0) &&
	       device_.writeRegister(kRegConfig, config_.dlpf_cfg) &&
	       device_.writeRegister(kRegGyroConfig, gyro_bits) &&
	       device_.writeRegister(kRegAccelConfig, accel_bits);
}

bool Mpu6050Driver::read(ImuRaw& raw) {
	uint8_t data[mpu6050::kRawDataSize];
	if (!device_.readRegisters(kRegAccelXoutH, data, sizeof(data))) return false;
	raw = mpu6050::parseRaw(data);
	return true;
}
