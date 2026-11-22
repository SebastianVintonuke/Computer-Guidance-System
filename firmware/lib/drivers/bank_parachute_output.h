#pragma once

#include "capacitor_bank.h"
#include "parachute_output_port.h"

/// IParachuteOutput implementation that fires one igniter of a CapacitorBank. The bank charges from prepare() on,
/// and fires one igniter at a time.
class BankParachuteOutput : public IParachuteOutput {
	public:
		/// @param bank The bank the igniter is on. Must outlive this object. It may be shared with the other output.
		/// @param channel 0 for the drogue, 1 for the main.
		BankParachuteOutput(CapacitorBank& bank, int channel) : bank_(bank), channel_(channel) {}

		/// Starts the bank, with the charge and every gate off.
		///
		/// @return true if the bank is ready.
		bool begin() override { return bank_.begin(); }

		/// Starts keeping the bank charged.
		void prepare(uint32_t) override { bank_.prepare(); }

		/// Asks the bank to fire this igniter.
		void deploy(uint32_t) override { bank_.request(channel_); }

		/// Stops charging the bank.
		void finish(uint32_t) override { bank_.finish(); }

		void update(uint32_t now_us) override { bank_.update(now_us); }

	private:
		CapacitorBank& bank_;
		int channel_;
};
