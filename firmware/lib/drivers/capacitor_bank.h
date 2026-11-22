#pragma once

#include <stdint.h>

#include "firing/bank_sequencer.h"

/// The capacitor bank of the Argentum board and its igniters: a charge switch, an ADC that reads the bank through
/// a divider, and one gate per igniter. firing::BankSequencer decides; this only reads and drives the pins.
///
/// Each igniter is used through a BankParachuteOutput.
class CapacitorBank {
	public:
		/// Creates the bank without touching the pins. Call begin() to start it.
		///
		/// @param charge_pin GPIO that switches the charge on when high.
		/// @param voltage_pin ADC GPIO that reads the bank through its divider.
		/// @param divider How many times the divider reduces the bank's voltage.
		/// @param drogue_gate_pin GPIO of the drogue's igniter gate.
		/// @param main_gate_pin GPIO of the main's igniter gate.
		/// @param config Thresholds and times of the firing.
		CapacitorBank(uint8_t charge_pin, uint8_t voltage_pin, float divider, uint8_t drogue_gate_pin,
		              uint8_t main_gate_pin, const firing::Config& config = {})
			: charge_pin_(charge_pin),
			  voltage_pin_(voltage_pin),
			  divider_(divider),
			  gate_pins_{drogue_gate_pin, main_gate_pin},
			  sequencer_(config) {}

		/// Leaves the charge and every gate off. Calling it again does nothing more.
		///
		/// @return true, because configuring pins cannot fail.
		bool begin();

		/// Keeps the bank charged from now on.
		void prepare() { sequencer_.prepare(); }

		/// Asks for one igniter to fire.
		///
		/// @param channel 0 for the drogue, 1 for the main.
		void request(int channel) { sequencer_.request(channel); }

		/// Stops charging and drops the firings that have not started.
		void finish() { sequencer_.finish(); }

		/// Reads the bank and applies what the sequence decides. Calling it more than once per loop is harmless.
		///
		/// @param now_us Current time.
		void update(uint32_t now_us);

		/// @return The voltage of the bank, in V.
		float voltage() const;

	private:
		uint8_t charge_pin_;
		uint8_t voltage_pin_;
		float divider_;
		uint8_t gate_pins_[firing::kChannelCount];
		firing::BankSequencer sequencer_;
		bool started_ = false;
};
