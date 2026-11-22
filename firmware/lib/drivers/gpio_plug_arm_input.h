#pragma once

#include <stdint.h>

#include "arm_input_port.h"

/// IArmInput implementation for a "remove before flight" plug: a shorted plug in a jack between a GPIO pin
/// and GND. With the plug in, the rocket is disarmed. Pulling it out arms it.
///
/// A cut wire also reads as the plug pulled out, so it would arm. To stop a jack that is unplugged or badly
/// soldered from the start, it only arms after it has seen the plug in since begin(). A wire that breaks
/// after that still arms.
class GpioPlugArmInput : public IArmInput {
	public:
		/// @param pin GPIO pin the jack is on.
		explicit GpioPlugArmInput(uint8_t pin) : pin_(pin) {}

		/// Configures the pin as an input with pull-up.
		void begin() override;

		/// @return true if the plug is out and was seen in since begin(), which means armed. false otherwise.
		bool closed() override;

	private:
		uint8_t pin_;
		bool seen_plug_ = false;
};
