#pragma once

#include "sensors/types.h"

/// Pure BMP280 model: decodes register bytes and converts raw counts to SI units.
///
/// Spec: log-format/sensors/bmp280.md
namespace bmp280 {

constexpr uint8_t kCalibrationSize = 24;  // Registers 0x88-0x9F.
constexpr uint8_t kRawDataSize = 6;       // Registers 0xF7-0xFC.

/// Samples averaged per measurement. Enum values are the register field values.
enum class Oversampling : uint8_t { X1 = 1, X2 = 2, X4 = 3, X8 = 4, X16 = 5 };

/// Noise filter coefficient. Enum values are the register field values.
enum class Filter : uint8_t { Off = 0, X2 = 1, X4 = 2, X8 = 3, X16 = 4 };

/// Settings the driver applies to the sensor.
struct Config {
		Oversampling pressure_oversampling = Oversampling::X8;
		Oversampling temperature_oversampling = Oversampling::X1;
		Filter filter = Filter::X4;
};

/// Factory calibration coefficients, unique to each chip: dig_T1-3 and dig_P1-9 in the datasheet.
struct Calibration {
		uint16_t t1;
		int16_t t2, t3;
		uint16_t p1;
		int16_t p2, p3, p4, p5, p6, p7, p8, p9;
};

/// Decodes the factory calibration.
///
/// @param data Bytes read from registers 0x88-0x9F.
/// @return The calibration coefficients.
Calibration parseCalibration(const uint8_t data[kCalibrationSize]);

/// Decodes a measurement.
///
/// @param data Bytes read from registers 0xF7-0xFC.
/// @return The pressure and temperature as 20-bit raw counts.
BaroRaw parseRaw(const uint8_t data[kRawDataSize]);

/// Checks whether a measurement can be used.
///
/// @param raw Measurement to check.
/// @return false if the pressure or temperature was skipped or is not ready, as happens until the
///         sensor has finished its first measurement. true otherwise.
bool isValid(const BaroRaw& raw);

/// Computes t_fine, the intermediate value shared by the temperature and pressure formulas.
///
/// @param raw_temperature Raw temperature reading.
/// @param calibration Factory calibration of the sensor.
/// @return The t_fine value defined by the datasheet.
int32_t computeTFine(uint32_t raw_temperature, const Calibration& calibration);

/// Computes the temperature from t_fine.
///
/// @param t_fine Result of computeTFine().
/// @return The temperature in hundredths of a degree Celsius.
int32_t temperatureCentiC(int32_t t_fine);

/// Computes the compensated pressure.
///
/// @param raw_pressure Raw pressure reading.
/// @param t_fine Result of computeTFine().
/// @param calibration Factory calibration of the sensor.
/// @return The pressure in Pa as Q24.8 fixed point, so 256 equals 1 Pa. 0 if the calibration would
///         cause a division by zero.
uint32_t pressureQ24_8(uint32_t raw_pressure, int32_t t_fine, const Calibration& calibration);

/// Converts a raw measurement to SI units.
///
/// @param raw Measurement to convert. Must pass isValid().
/// @param calibration Factory calibration of the sensor.
/// @return The pressure in Pa and the temperature in degrees Celsius.
BaroSample toSi(const BaroRaw& raw, const Calibration& calibration);

}  // namespace bmp280
