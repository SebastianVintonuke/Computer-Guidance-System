#pragma once

#include <Wire.h>

#include <random>

#include "flight_model.h"
#include "sensors/bmp280_model.h"

/// A BMP280 seen through its registers: it answers as the chip does and measures the flight, with
/// noise. Until the driver starts it, its measurements are marked as skipped, as in the chip.
///
/// It does not model the chip's noise filter.
class FakeBmp280 : public I2cTarget {
	public:
		/// @param rocket The flight it measures. Must outlive this object.
		/// @param random Source of the noise. Must outlive this object.
		FakeBmp280(const FlightModel& rocket, std::mt19937& random);

		void writeRegister(uint8_t reg, uint8_t value) override;
		void readRegisters(uint8_t reg, uint8_t* data, size_t size) override;

	private:
		/// Takes a new measurement and puts it in the data registers.
		void updateDataRegisters();

		/// Fills the data registers with the marks of a skipped measurement.
		void markDataSkipped();

		const FlightModel& rocket_;
		std::mt19937& random_;
		bmp280::Calibration calibration_;
		uint8_t registers_[256] = {};
};
