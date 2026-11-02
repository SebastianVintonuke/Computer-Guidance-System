#pragma once

#include "barometer_port.h"
#include "i2c_device.h"
#include "sensors/bmp280_model.h"

/// IBarometer implementation for the BMP280 over I2C.
///
/// The bus must already be started with Wire.begin().
class Bmp280Driver : public IBarometer {
	public:
		static constexpr uint8_t kDefaultAddress = 0x76;

		/// Creates the driver without touching the bus. Call begin() to start the sensor.
		///
		/// @param wire Bus the sensor is on. Must outlive this object.
		/// @param address I2C address of the sensor: 0x76 or 0x77.
		/// @param config Settings that begin() applies to the sensor.
		explicit Bmp280Driver(TwoWire& wire, uint8_t address = kDefaultAddress,
		                      const bmp280::Config& config = {})
			: device_(wire, address), config_(config) {}

		/// Checks the chip ID, resets the sensor, reads its calibration and applies the config.
		///
		/// Blocks for about 10 ms while the sensor resets. Must succeed before calling read().
		///
		/// @return true if the sensor is ready, false if it could not be initialized.
		bool begin() override;

		/// Reads the latest pressure and temperature measurement.
		///
		/// @param[out] raw Receives the measurement in raw counts. Left unchanged on failure.
		/// @return true if raw was filled, false if the read failed or no valid measurement is
		///         available yet.
		bool read(BaroRaw& raw) override;

		/// @return The settings that begin() applies to the sensor.
		const bmp280::Config& config() const { return config_; }

		/// @return The I2C address of the sensor.
		uint8_t address() const { return device_.address(); }

		/// @return The factory calibration. Only valid after begin() succeeds.
		const bmp280::Calibration& calibration() const { return calibration_; }

	private:
		I2cDevice device_;
		bmp280::Config config_;
		bmp280::Calibration calibration_{};
};
