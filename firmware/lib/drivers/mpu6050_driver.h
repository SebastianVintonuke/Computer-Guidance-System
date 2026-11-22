#pragma once

#include "i2c_device.h"
#include "imu_port.h"
#include "sensors/mpu6050_model.h"

/// IImu implementation for the MPU6050 over I2C.
///
/// Also accepts an MPU6500 (WHO_AM_I 0x70). It has the same registers and scale factors, so its samples
/// convert and log exactly like an MPU6050's.
///
/// The bus must already be started with Wire.begin().
class Mpu6050Driver : public IImu {
	public:
		static constexpr uint8_t kDefaultAddress = 0x68;

		/// Creates the driver without touching the bus. Call begin() to start the sensor.
		///
		/// @param wire Bus the sensor is on. Must outlive this object.
		/// @param address I2C address of the sensor: 0x68 or 0x69.
		/// @param config Settings that begin() applies to the sensor.
		explicit Mpu6050Driver(TwoWire& wire, uint8_t address = kDefaultAddress,
		                       const mpu6050::Config& config = {})
			: device_(wire, address), config_(config) {}

		/// Checks the WHO_AM_I register (MPU6050 or MPU6500), resets the sensor and applies the config.
		///
		/// Blocks for about 100 ms while the sensor resets. Must succeed before calling read().
		///
		/// @return true if the sensor is ready, false if it could not be initialized.
		bool begin() override;

		/// Reads the latest accelerometer and gyroscope sample.
		///
		/// @param[out] raw Receives the sample in raw counts. Left unchanged on failure.
		/// @return true if raw was filled, false if the read failed.
		bool read(ImuRaw& raw) override;

		/// @return The settings that begin() applies to the sensor.
		const mpu6050::Config& config() const { return config_; }

		/// @return The I2C address of the sensor.
		uint8_t address() const { return device_.address(); }

	private:
		I2cDevice device_;
		mpu6050::Config config_;
};
