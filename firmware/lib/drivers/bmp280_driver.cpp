#include "bmp280_driver.h"

#include <Arduino.h>

namespace {

constexpr uint8_t kRegCalibration = 0x88;
constexpr uint8_t kRegChipId = 0xD0;
constexpr uint8_t kRegReset = 0xE0;
constexpr uint8_t kRegCtrlMeas = 0xF4;
constexpr uint8_t kRegConfig = 0xF5;
constexpr uint8_t kRegPressMsb = 0xF7;

constexpr uint8_t kChipIdValue = 0x58;
constexpr uint8_t kResetValue = 0xB6;
constexpr uint8_t kModeNormal = 0x03;
constexpr uint32_t kResetDelayMs = 10;

}  // namespace

bool Bmp280Driver::begin() {
	uint8_t chip_id = 0;
	if (!device_.readRegisters(kRegChipId, &chip_id, 1) || chip_id != kChipIdValue) return false;

	if (!device_.writeRegister(kRegReset, kResetValue)) return false;
	delay(kResetDelayMs);

	uint8_t calibration_data[bmp280::kCalibrationSize];
	if (!device_.readRegisters(kRegCalibration, calibration_data, sizeof(calibration_data))) return false;
	calibration_ = bmp280::parseCalibration(calibration_data);

	// The config register must be written before leaving sleep mode.
	const uint8_t filter_bits = static_cast<uint8_t>(config_.filter) << 2;
	const uint8_t ctrl_meas = (static_cast<uint8_t>(config_.temperature_oversampling) << 5) |
	                          (static_cast<uint8_t>(config_.pressure_oversampling) << 2) | kModeNormal;
	return device_.writeRegister(kRegConfig, filter_bits) && device_.writeRegister(kRegCtrlMeas, ctrl_meas);
}

bool Bmp280Driver::read(BaroRaw& raw) {
	uint8_t data[bmp280::kRawDataSize];
	if (!device_.readRegisters(kRegPressMsb, data, sizeof(data))) return false;
	const BaroRaw parsed = bmp280::parseRaw(data);
	if (!bmp280::isValid(parsed)) return false;
	raw = parsed;
	return true;
}
