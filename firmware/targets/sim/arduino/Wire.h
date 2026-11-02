#pragma once

#include <stddef.h>
#include <stdint.h>

/// A fake device on the fake I2C bus, seen as its registers.
class I2cTarget {
	public:
		virtual ~I2cTarget() = default;

		/// Handles a write to a register.
		///
		/// @param reg Address of the register.
		/// @param value Byte written.
		virtual void writeRegister(uint8_t reg, uint8_t value) = 0;

		/// Handles a read of consecutive registers.
		///
		/// @param reg Address of the first register.
		/// @param[out] data Receives the bytes.
		/// @param size Number of bytes to read.
		virtual void readRegisters(uint8_t reg, uint8_t* data, size_t size) = 0;
};

/// The part of Arduino's TwoWire the drivers use, connected to fake devices instead of pins.
class TwoWire {
	public:
		void begin() {}
		void setClock(uint32_t) {}

		/// Connects a fake device to the bus. An address with no device does not answer.
		///
		/// @param address I2C address of the device.
		/// @param target The device. Must outlive this object.
		void attach(uint8_t address, I2cTarget& target);

		void beginTransmission(uint8_t address);
		size_t write(uint8_t value);
		uint8_t endTransmission(bool stop = true);
		size_t requestFrom(uint8_t address, size_t size);
		size_t readBytes(uint8_t* data, size_t size);

	private:
		static constexpr size_t kBufferSize = 256;
		static constexpr size_t kMaxTargets = 4;
		struct Attached {
				uint8_t address;
				I2cTarget* target;
		};

		I2cTarget* find(uint8_t address) const;

		Attached targets_[kMaxTargets] = {};
		size_t target_count_ = 0;
		uint8_t tx_address_ = 0;
		uint8_t tx_[kBufferSize] = {};
		size_t tx_size_ = 0;
		uint8_t rx_[kBufferSize] = {};
		size_t rx_size_ = 0;
		uint8_t next_reg_ = 0;
};

extern TwoWire Wire;
