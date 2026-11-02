#pragma once

#include <stdint.h>

#include "parachute_output_port.h"

/// IParachuteOutput implementation that gives one timed high pulse on a GPIO pin.
///
/// On the bench the pin drives a LED, to see the order without a charge. A pin cannot fire a charge by
/// itself: see "Antes de conectar un paracaídas" in docs/state-machine.md.
class GpioParachuteOutput : public IParachuteOutput {
	public:
		/// @param pin GPIO pin of the output.
		/// @param pulse_ms How long the pin stays high after deploy().
		GpioParachuteOutput(uint8_t pin, uint32_t pulse_ms) : pin_(pin), pulse_us_(pulse_ms * 1000) {}

		/// Configures the pin as an output and leaves it low.
		///
		/// @return true, because configuring a pin cannot fail.
		bool begin() override;

		void deploy(uint32_t now_us) override;
		void update(uint32_t now_us) override;

	private:
		uint8_t pin_;
		uint32_t pulse_us_;
		bool deployed_ = false;
		bool pulse_active_ = false;
		uint32_t pulse_start_us_ = 0;
};
