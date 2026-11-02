#include "gpio_indicator.h"

#include <Arduino.h>

void GpioIndicator::begin() {
	pinMode(buzzer_pin_, OUTPUT);
	pinMode(led_pin_, OUTPUT);
	set(false);
}

void GpioIndicator::set(bool on) {
	digitalWrite(buzzer_pin_, on ? HIGH : LOW);
	digitalWrite(led_pin_, on ? HIGH : LOW);
}
