#pragma once

#include <Wire.h>

#include <random>

#include "flight_model.h"

/// An MPU6050 seen through its registers: it answers as the chip does and measures the flight, with
/// bias and noise. It applies the ranges that the driver configures.
class FakeMpu6050 : public I2cTarget {
	public:
		/// @param rocket The flight it measures. Must outlive this object.
		/// @param random Source of the noise. Must outlive this object.
		FakeMpu6050(const FlightModel& rocket, std::mt19937& random);

		void writeRegister(uint8_t reg, uint8_t value) override;
		void readRegisters(uint8_t reg, uint8_t* data, size_t size) override;

	private:
		/// Takes a new sample and puts it in the data registers.
		void updateDataRegisters();

		const FlightModel& rocket_;
		std::mt19937& random_;
		uint8_t registers_[256] = {};
};
