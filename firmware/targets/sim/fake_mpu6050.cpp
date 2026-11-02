#include "fake_mpu6050.h"

#include <math.h>
#include <string.h>

namespace {

constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegGyroXoutH = 0x43;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegWhoAmI = 0x75;

constexpr uint8_t kDeviceReset = 0x80;
constexpr uint8_t kSleep = 0x40;
constexpr uint8_t kWhoAmIValue = 0x68;

constexpr double kGravityMs2 = 9.80665;
constexpr double kPi = 3.141592653589793;
constexpr double kAccelLsbPerG[] = {16384.0, 8192.0, 4096.0, 2048.0};
constexpr double kGyroLsbPerDps[] = {131.0, 65.5, 32.8, 16.4};

// Errors of the sensor, in the order of the datasheet's typical values.
constexpr double kAccelBiasMs2[] = {0.08, -0.05, 0.12};
constexpr double kAccelNoiseMs2 = 0.04;
constexpr double kGyroBiasRadS[] = {0.020, -0.012, 0.035};
constexpr double kGyroNoiseRadS = 0.002;

void putInt16(uint8_t* data, double value) {
	const double limited = fmin(fmax(round(value), -32768.0), 32767.0);
	const int16_t counts = static_cast<int16_t>(limited);
	data[0] = static_cast<uint16_t>(counts) >> 8;
	data[1] = static_cast<uint16_t>(counts) & 0xFF;
}

}  // namespace

FakeMpu6050::FakeMpu6050(const FlightModel& rocket, std::mt19937& random) : rocket_(rocket), random_(random) {
	registers_[kRegPwrMgmt1] = kSleep;
	registers_[kRegWhoAmI] = kWhoAmIValue;
}

void FakeMpu6050::writeRegister(uint8_t reg, uint8_t value) {
	if (reg == kRegPwrMgmt1 && (value & kDeviceReset) != 0) {
		memset(registers_, 0, sizeof(registers_));
		registers_[kRegPwrMgmt1] = kSleep;
		registers_[kRegWhoAmI] = kWhoAmIValue;
		return;
	}
	registers_[reg] = value;
}

void FakeMpu6050::readRegisters(uint8_t reg, uint8_t* data, size_t size) {
	if (reg == kRegAccelXoutH && (registers_[kRegPwrMgmt1] & kSleep) == 0) updateDataRegisters();
	for (size_t i = 0; i < size; i++) data[i] = registers_[static_cast<uint8_t>(reg + i)];
}

void FakeMpu6050::updateDataRegisters() {
	const BodyMotion motion = rocket_.motion();
	std::normal_distribution<double> gaussian;
	const double accel_noise_ms2 = hypot(kAccelNoiseMs2, motion.vibration_ms2);
	const double accel_ms2[] = {motion.ax, motion.ay, motion.az};
	const double gyro_rad_s[] = {motion.gx, motion.gy, motion.gz};

	const double accel_lsb_per_ms2 = kAccelLsbPerG[(registers_[kRegAccelConfig] >> 3) & 0x3] / kGravityMs2;
	const double gyro_lsb_per_rad_s = kGyroLsbPerDps[(registers_[kRegGyroConfig] >> 3) & 0x3] * 180.0 / kPi;
	for (int axis = 0; axis < 3; axis++) {
		const double accel = accel_ms2[axis] + kAccelBiasMs2[axis] + gaussian(random_) * accel_noise_ms2;
		const double gyro = gyro_rad_s[axis] + kGyroBiasRadS[axis] + gaussian(random_) * kGyroNoiseRadS;
		putInt16(&registers_[kRegAccelXoutH + axis * 2], accel * accel_lsb_per_ms2);
		putInt16(&registers_[kRegGyroXoutH + axis * 2], gyro * gyro_lsb_per_rad_s);
	}
}
