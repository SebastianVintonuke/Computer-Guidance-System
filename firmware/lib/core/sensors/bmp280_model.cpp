#include "sensors/bmp280_model.h"

#include "generated_constants.h"

namespace bmp280 {
namespace {

uint16_t littleEndianU16(const uint8_t* data) {
	return static_cast<uint16_t>((static_cast<uint16_t>(data[1]) << 8) | data[0]);
}

int16_t littleEndianI16(const uint8_t* data) { return static_cast<int16_t>(littleEndianU16(data)); }

uint32_t parseAdc20(const uint8_t* data) {
	return (static_cast<uint32_t>(data[0]) << 12) | (static_cast<uint32_t>(data[1]) << 4) | (data[2] >> 4);
}

}  // namespace

Calibration parseCalibration(const uint8_t data[kCalibrationSize]) {
	Calibration calibration;
	calibration.t1 = littleEndianU16(data + 0);
	calibration.t2 = littleEndianI16(data + 2);
	calibration.t3 = littleEndianI16(data + 4);
	calibration.p1 = littleEndianU16(data + 6);
	calibration.p2 = littleEndianI16(data + 8);
	calibration.p3 = littleEndianI16(data + 10);
	calibration.p4 = littleEndianI16(data + 12);
	calibration.p5 = littleEndianI16(data + 14);
	calibration.p6 = littleEndianI16(data + 16);
	calibration.p7 = littleEndianI16(data + 18);
	calibration.p8 = littleEndianI16(data + 20);
	calibration.p9 = littleEndianI16(data + 22);
	return calibration;
}

BaroRaw parseRaw(const uint8_t data[kRawDataSize]) {
	BaroRaw raw;
	raw.pressure = parseAdc20(data + 0);
	raw.temperature = parseAdc20(data + 3);
	return raw;
}

bool isValid(const BaroRaw& raw) {
	return raw.pressure != constants::sensors::kBmp280SkippedMeasurement &&
	       raw.temperature != constants::sensors::kBmp280SkippedMeasurement;
}

// Integer compensation from the Bosch datasheet (BST-BMP280-DS001).
int32_t computeTFine(uint32_t raw_temperature, const Calibration& calibration) {
	const int32_t adc = static_cast<int32_t>(raw_temperature);
	const int32_t t1 = calibration.t1;
	const int32_t var1 = ((adc / 8 - t1 * 2) * calibration.t2) >> 11;
	const int32_t delta = adc / 16 - t1;
	const int32_t var2 = (((delta * delta) >> 12) * calibration.t3) >> 14;
	return var1 + var2;
}

int32_t temperatureCentiC(int32_t t_fine) { return (t_fine * 5 + 128) >> 8; }

uint32_t pressureQ24_8(uint32_t raw_pressure, int32_t t_fine, const Calibration& calibration) {
	int64_t var1 = static_cast<int64_t>(t_fine) - 128000;
	int64_t var2 = var1 * var1 * calibration.p6;
	var2 += var1 * calibration.p5 * (INT64_C(1) << 17);
	var2 += static_cast<int64_t>(calibration.p4) * (INT64_C(1) << 35);
	var1 = ((var1 * var1 * calibration.p3) >> 8) + var1 * calibration.p2 * (INT64_C(1) << 12);
	var1 = (((INT64_C(1) << 47) + var1) * calibration.p1) >> 33;
	if (var1 == 0) return 0;

	int64_t p = 1048576 - static_cast<int64_t>(raw_pressure);
	p = ((p * (INT64_C(1) << 31) - var2) * 3125) / var1;
	var1 = (calibration.p9 * (p >> 13) * (p >> 13)) >> 25;
	var2 = (calibration.p8 * p) >> 19;
	p = ((p + var1 + var2) >> 8) + static_cast<int64_t>(calibration.p7) * 16;
	return static_cast<uint32_t>(p);
}

BaroSample toSi(const BaroRaw& raw, const Calibration& calibration) {
	const int32_t t_fine = computeTFine(raw.temperature, calibration);
	BaroSample sample;
	sample.pressure_pa = pressureQ24_8(raw.pressure, t_fine, calibration) / 256.0f;
	sample.temperature_c = temperatureCentiC(t_fine) / 100.0f;
	return sample;
}

}  // namespace bmp280
