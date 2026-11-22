#pragma once

#include <stdint.h>

#include "parachute_output_port.h"

/// IParachuteOutput implementation that gives one timed high pulse on a GPIO pin.
///
/// On the bench the pin drives a LED, to see the order without a charge. A pin cannot fire a charge by
/// itself: on the Argentum board, BankParachuteOutput charges the capacitor bank too.
class GpioParachuteOutput : public IParachuteOutput {
	public:
		/// @param pin GPIO pin of the output.
		/// @param pulse_ms How long the pin stays high after deploy().
		GpioParachuteOutput(uint8_t pin, uint32_t pulse_ms) : pin_(pin), pulse_us_(pulse_ms * 1000) {}

		/// Configures the pin as an output and leaves it low.
		///
		/// @return true, because configuring a pin cannot fail.
		bool begin() override;

		/// Does nothing: a LED needs no preparing.
		void prepare(uint32_t) override {}

		void deploy(uint32_t now_us) override;

		/// Does nothing: a pulse under way ends on its own.
		void finish(uint32_t) override {}

		void update(uint32_t now_us) override;

	private:
		uint8_t pin_;
		uint32_t pulse_us_;
		bool deployed_ = false;
		bool pulse_active_ = false;
		uint32_t pulse_start_us_ = 0;
};
