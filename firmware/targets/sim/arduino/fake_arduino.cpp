#include <string.h>

#include "Arduino.h"
#include "Wire.h"

namespace {

constexpr uint8_t kNoDeviceError = 2;  // The value of Arduino's endTransmission for a NACK.
constexpr size_t kPinCount = 48;

uint64_t now_us = 0;
bool arm_pin_grounded = false;
bool pin_high[kPinCount] = {};
uint32_t pin_rising_edges[kPinCount] = {};

}  // namespace

uint32_t micros() { return static_cast<uint32_t>(now_us); }

uint32_t millis() { return static_cast<uint32_t>(now_us / 1000); }

void delay(uint32_t ms) { now_us += static_cast<uint64_t>(ms) * 1000; }

void pinMode(uint8_t, int) {}

// The only input is the arm pin, with its pull-up.
int digitalRead(uint8_t) { return arm_pin_grounded ? LOW : HIGH; }

void digitalWrite(uint8_t pin, int value) {
	const bool high = value == HIGH;
	if (high && !pin_high[pin]) pin_rising_edges[pin]++;
	pin_high[pin] = high;
}

void analogReadResolution(int) {}

int analogRead(uint8_t) { return 0; }

uint32_t sim::risingEdges(uint8_t pin) { return pin_rising_edges[pin]; }

void sim::advanceTime(uint32_t us) { now_us += us; }

void sim::setArmPinGrounded(bool grounded) { arm_pin_grounded = grounded; }

TwoWire Wire;

void TwoWire::attach(uint8_t address, I2cTarget& target) {
	if (target_count_ < kMaxTargets) targets_[target_count_++] = Attached{address, &target};
}

void TwoWire::beginTransmission(uint8_t address) {
	tx_address_ = address;
	tx_size_ = 0;
}

size_t TwoWire::write(uint8_t value) {
	if (tx_size_ == kBufferSize) return 0;
	tx_[tx_size_++] = value;
	return 1;
}

uint8_t TwoWire::endTransmission(bool) {
	I2cTarget* target = find(tx_address_);
	if (target == nullptr) return kNoDeviceError;
	if (tx_size_ == 0) return 0;

	// The first byte selects the register. The rest are written from there on.
	next_reg_ = tx_[0];
	for (size_t i = 1; i < tx_size_; i++) target->writeRegister(next_reg_ + i - 1, tx_[i]);
	return 0;
}

size_t TwoWire::requestFrom(uint8_t address, size_t size) {
	rx_size_ = 0;
	I2cTarget* target = find(address);
	if (target == nullptr || size > kBufferSize) return 0;
	target->readRegisters(next_reg_, rx_, size);
	rx_size_ = size;
	return size;
}

size_t TwoWire::readBytes(uint8_t* data, size_t size) {
	const size_t count = size < rx_size_ ? size : rx_size_;
	memcpy(data, rx_, count);
	return count;
}

I2cTarget* TwoWire::find(uint8_t address) const {
	for (size_t i = 0; i < target_count_; i++) {
		if (targets_[i].address == address) return targets_[i].target;
	}
	return nullptr;
}
