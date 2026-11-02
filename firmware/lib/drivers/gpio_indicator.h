#pragma once

#include <stdint.h>

#include "indicator_port.h"

/// IIndicator implementation for an active buzzer and a LED, each one on a GPIO pin.
///
/// A high pin turns them on. The buzzer must be behind a transistor, because it can draw more current
/// than a pin should give. See hardware/README.md.
class GpioIndicator : public IIndicator {
	public:
		/// @param buzzer_pin GPIO pin that switches the buzzer.
		/// @param led_pin GPIO pin of the LED.
		GpioIndicator(uint8_t buzzer_pin, uint8_t led_pin) : buzzer_pin_(buzzer_pin), led_pin_(led_pin) {}

		/// Configures both pins as outputs and leaves them off.
		void begin() override;

		/// Turns the buzzer and the LED on or off.
		///
		/// @param on true to turn them on, false to turn them off.
		void set(bool on) override;

	private:
		uint8_t buzzer_pin_;
		uint8_t led_pin_;
};
