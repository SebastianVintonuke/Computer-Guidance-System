#include "fake_bmp280.h"

#include <math.h>

namespace {

constexpr uint8_t kRegCalibration = 0x88;
constexpr uint8_t kRegChipId = 0xD0;
constexpr uint8_t kRegReset = 0xE0;
constexpr uint8_t kRegCtrlMeas = 0xF4;
constexpr uint8_t kRegConfig = 0xF5;
constexpr uint8_t kRegPressMsb = 0xF7;
constexpr uint8_t kRegTempMsb = 0xFA;

constexpr uint8_t kChipIdValue = 0x58;
constexpr uint8_t kResetValue = 0xB6;
constexpr uint8_t kModeMask = 0x03;
constexpr uint8_t kModeNormal = 0x03;
constexpr uint32_t kSkippedMeasurement = 0x80000;
constexpr uint32_t kMaxRaw = 0xFFFFF;

// The coefficients of the datasheet's example, and the air of an ordinary day at the launch site.
constexpr bmp280::Calibration kCalibration = {27504, 26435, -1000, 36477, -10685, 3024,
                                              2855,  140,   -7,    15500, -14600, 6000};
constexpr double kGroundPressurePa = 100800.0;
constexpr double kGroundTemperatureC = 22.0;
constexpr double kLapseRateCPerM = 0.0065;
constexpr double kPressureNoisePa = 2.0;

void putRaw(uint8_t* data, uint32_t raw) {
	data[0] = (raw >> 12) & 0xFF;
	data[1] = (raw >> 4) & 0xFF;
	data[2] = (raw << 4) & 0xF0;
}

void putLe16(uint8_t* data, uint16_t value) {
	data[0] = value & 0xFF;
	data[1] = value >> 8;
}

// The formulas only go from raw to physical, so the raw value for a physical one is searched for.
uint32_t rawForTemperature(double temperature_c, const bmp280::Calibration& calibration) {
	const int32_t target_centi_c = static_cast<int32_t>(lround(temperature_c * 100.0));
	uint32_t low = 0, high = kMaxRaw;
	while (low < high) {
		const uint32_t middle = low + (high - low) / 2;
		const int32_t t_fine = bmp280::computeTFine(middle, calibration);
		if (bmp280::temperatureCentiC(t_fine) < target_centi_c) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return low;
}

// The pressure falls as the raw value rises.
uint32_t rawForPressure(double pressure_pa, int32_t t_fine, const bmp280::Calibration& calibration) {
	const double target_q24_8 = pressure_pa * 256.0;
	uint32_t low = 0, high = kMaxRaw;
	while (low < high) {
		const uint32_t middle = low + (high - low) / 2;
		if (bmp280::pressureQ24_8(middle, t_fine, calibration) > target_q24_8) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return low;
}

}  // namespace

FakeBmp280::FakeBmp280(const FlightModel& rocket, std::mt19937& random)
	: rocket_(rocket), random_(random), calibration_(kCalibration) {
	const uint16_t coefficients[] = {calibration_.t1,
	                                 static_cast<uint16_t>(calibration_.t2),
	                                 static_cast<uint16_t>(calibration_.t3),
	                                 calibration_.p1,
	                                 static_cast<uint16_t>(calibration_.p2),
	                                 static_cast<uint16_t>(calibration_.p3),
	                                 static_cast<uint16_t>(calibration_.p4),
	                                 static_cast<uint16_t>(calibration_.p5),
	                                 static_cast<uint16_t>(calibration_.p6),
	                                 static_cast<uint16_t>(calibration_.p7),
	                                 static_cast<uint16_t>(calibration_.p8),
	                                 static_cast<uint16_t>(calibration_.p9)};
	for (size_t i = 0; i < bmp280::kCalibrationSize / 2; i++) {
		putLe16(&registers_[kRegCalibration + i * 2], coefficients[i]);
	}
	registers_[kRegChipId] = kChipIdValue;
	markDataSkipped();
}

void FakeBmp280::writeRegister(uint8_t reg, uint8_t value) {
	if (reg == kRegReset) {
		if (value == kResetValue) {
			registers_[kRegCtrlMeas] = 0;
			registers_[kRegConfig] = 0;
			markDataSkipped();
		}
		return;
	}
	registers_[reg] = value;
}

void FakeBmp280::readRegisters(uint8_t reg, uint8_t* data, size_t size) {
	if (reg == kRegPressMsb && (registers_[kRegCtrlMeas] & kModeMask) == kModeNormal) updateDataRegisters();
	for (size_t i = 0; i < size; i++) data[i] = registers_[static_cast<uint8_t>(reg + i)];
}

void FakeBmp280::updateDataRegisters() {
	std::normal_distribution<double> gaussian;
	const double altitude_m = rocket_.altitudeM();
	const double pressure_pa =
		kGroundPressurePa * pow(1.0 - altitude_m / 44330.0, 5.255) + gaussian(random_) * kPressureNoisePa;
	const double temperature_c = kGroundTemperatureC - kLapseRateCPerM * altitude_m;

	const uint32_t raw_temperature = rawForTemperature(temperature_c, calibration_);
	const int32_t t_fine = bmp280::computeTFine(raw_temperature, calibration_);
	putRaw(&registers_[kRegPressMsb], rawForPressure(pressure_pa, t_fine, calibration_));
	putRaw(&registers_[kRegTempMsb], raw_temperature);
}

void FakeBmp280::markDataSkipped() {
	putRaw(&registers_[kRegPressMsb], kSkippedMeasurement);
	putRaw(&registers_[kRegTempMsb], kSkippedMeasurement);
}
