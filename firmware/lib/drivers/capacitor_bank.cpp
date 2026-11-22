#include "capacitor_bank.h"

#include <Arduino.h>

namespace {

constexpr int kAdcBits = 12;
constexpr float kAdcMax = 4095.0f;
constexpr float kAdcReferenceV = 3.3f;

/// Leaves a pin as an output, low, without going high on the way.
void outputLow(uint8_t pin) {
	digitalWrite(pin, LOW);
	pinMode(pin, OUTPUT);
}

}  // namespace

bool CapacitorBank::begin() {
	if (started_) return true;
	started_ = true;
	outputLow(charge_pin_);
	for (uint8_t pin : gate_pins_) outputLow(pin);
	analogReadResolution(kAdcBits);
	return true;
}

void CapacitorBank::update(uint32_t now_us) {
	const firing::Command command = sequencer_.update(now_us, voltage());
	// Off before on, so that the charge and a gate are never on together, not even between two writes.
	if (!command.charge) digitalWrite(charge_pin_, LOW);
	for (int channel = 0; channel < firing::kChannelCount; channel++) {
		if (!command.gate[channel]) digitalWrite(gate_pins_[channel], LOW);
	}
	if (command.charge) digitalWrite(charge_pin_, HIGH);
	for (int channel = 0; channel < firing::kChannelCount; channel++) {
		if (command.gate[channel]) digitalWrite(gate_pins_[channel], HIGH);
	}
}

float CapacitorBank::voltage() const { return analogRead(voltage_pin_) * kAdcReferenceV / kAdcMax * divider_; }
