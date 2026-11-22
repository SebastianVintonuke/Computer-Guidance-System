#include "gpio_plug_arm_input.h"

#include <Arduino.h>

void GpioPlugArmInput::begin() { pinMode(pin_, INPUT_PULLUP); }

bool GpioPlugArmInput::closed() {
	const bool plug_in = digitalRead(pin_) == LOW;
	if (plug_in) seen_plug_ = true;
	return seen_plug_ && !plug_in;
}
