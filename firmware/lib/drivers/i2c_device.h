#pragma once

#include <Wire.h>

/// Register access to one device on an I2C bus.
class I2cDevice {
	public:
		/// @param wire Bus the device is on. Must outlive this object.
		/// @param address I2C address of the device.
		I2cDevice(TwoWire& wire, uint8_t address) : wire_(wire), address_(address) {}

		/// Writes one register.
		///
		/// @param reg Address of the register.
		/// @param value Byte to write.
		/// @return true if the transfer succeeded, false otherwise.
		bool writeRegister(uint8_t reg, uint8_t value) {
			wire_.beginTransmission(address_);
			wire_.write(reg);
			wire_.write(value);
			return wire_.endTransmission() == 0;
		}

		/// Reads consecutive registers.
		///
		/// @param reg Address of the first register.
		/// @param[out] data Receives the bytes. Must hold size bytes. Left unchanged on failure.
		/// @param size Number of bytes to read.
		/// @return true if data was filled, false if the transfer failed or returned too few bytes.
		bool readRegisters(uint8_t reg, uint8_t* data, size_t size) {
			wire_.beginTransmission(address_);
			wire_.write(reg);
			if (wire_.endTransmission(false) != 0) return false;
			if (wire_.requestFrom(address_, size) != size) return false;
			wire_.readBytes(data, size);
			return true;
		}

		/// @return The I2C address of the device.
		uint8_t address() const { return address_; }

	private:
		TwoWire& wire_;
		uint8_t address_;
};
