#include "gpio_parachute_output.h"

#include <Arduino.h>

bool GpioParachuteOutput::begin() {
	// Low before it becomes an output, so that the pin never goes high on the way.
	digitalWrite(pin_, LOW);
	pinMode(pin_, OUTPUT);
	return true;
}

void GpioParachuteOutput::deploy(uint32_t now_us) {
	if (deployed_) return;
	deployed_ = true;
	pulse_active_ = true;
	pulse_start_us_ = now_us;
	digitalWrite(pin_, HIGH);
}

void GpioParachuteOutput::update(uint32_t now_us) {
	if (!pulse_active_ || now_us - pulse_start_us_ < pulse_us_) return;
	pulse_active_ = false;
	digitalWrite(pin_, LOW);
}
