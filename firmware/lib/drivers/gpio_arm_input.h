#pragma once

#include <stdint.h>

#include "arm_input_port.h"

/// IArmInput implementation for a switch between a GPIO pin and GND.
///
/// Uses the internal pull-up, so a cut wire reads as open, which means disarmed.
class GpioArmInput : public IArmInput {
	public:
		/// @param pin GPIO pin the switch is on.
		explicit GpioArmInput(uint8_t pin) : pin_(pin) {}

		/// Configures the pin as an input with pull-up.
		void begin() override;

		/// @return true if the switch is closed, which means armed. false if it is open.
		bool closed() override;

	private:
		uint8_t pin_;
};
