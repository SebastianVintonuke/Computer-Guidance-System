#pragma once

#include <stdint.h>

#include "generated_constants.h"

/// Pure logic of firing the charges from one capacitor bank: when to charge it, when to cut the charge and when to
/// pulse each igniter. It does no I/O: the caller reads the bank and applies the command.
///
/// Spec: "Firing from the bank" in docs/state-machine.md
namespace firing {

/// Igniters on the bank: 0 opens the drogue, 1 the main.
constexpr int kChannelCount = 2;

/// Thresholds and times.
struct Config {
		float min_fire_v = constants::firing::kMinFireV;
		uint32_t max_charge_wait_ms = constants::firing::kMaxChargeWaitMs;
		uint32_t charge_off_settle_ms = constants::firing::kChargeOffSettleMs;
		uint32_t pulse_ms = constants::firing::kPulseMs;
};

/// What the pins must do now.
struct Command {
		/// true to switch the charge on.
		bool charge = false;
		/// true to switch each igniter on.
		bool gate[kChannelCount] = {};
};

/// Charges the bank and fires one igniter at a time, each only once.
///
/// A firing charges the bank up to min_fire_v, or for max_charge_wait_ms at most, cuts the charge for
/// charge_off_settle_ms and switches the igniter on for pulse_ms. Never two igniters or the charge at the same
/// time. Time is in µs and may wrap around, but must not go backwards.
class BankSequencer {
	public:
		/// @param config Thresholds and times to use.
		explicit BankSequencer(const Config& config = {}) : config_(config) {}

		/// The flight is confirmed: from now on the bank stays charged between firings, until the last one.
		void prepare();

		/// Asks for one igniter to fire. It waits behind the one firing, if any. Only the first call per channel counts.
		///
		/// @param channel 0 for the drogue, 1 for the main. Anything else is ignored.
		void request(int channel);

		/// The flight is over: stops charging and drops the firings that have not started. One under way ends.
		void finish();

		/// Advances the sequence.
		///
		/// @param now_us Current time.
		/// @param bank_v Voltage of the bank, in V.
		/// @return What the charge switch and the igniters must do now.
		Command update(uint32_t now_us, float bank_v);

		/// @param channel 0 for the drogue, 1 for the main.
		/// @return true if that igniter's pulse already ended.
		bool fired(int channel) const;

	private:
		enum class Step : uint8_t { Idle, Charging, Settling, Pulsing };

		/// Moves to another step.
		///
		/// @param step Step to move to.
		/// @param now_us Current time.
		void enter(Step step, uint32_t now_us);

		/// @return true if every igniter already fired.
		bool allFired() const;

		/// @return The next channel to fire, or -1 if none is waiting.
		int nextChannel() const;

		Config config_;
		bool keep_charged_ = false;
		bool finished_ = false;
		bool requested_[kChannelCount] = {};
		bool fired_[kChannelCount] = {};
		Step step_ = Step::Idle;
		int channel_ = -1;
		uint32_t step_start_us_ = 0;
};

}  // namespace firing
