#include "flight/indicator_pattern.h"

namespace flight {
namespace {

constexpr uint32_t kUsPerMs = 1000;

/// A group of beeps that repeats.
struct Pattern {
		uint32_t on_ms;
		uint32_t gap_ms;
		uint32_t beeps;
		uint32_t period_ms;
};

constexpr Pattern kSilent = {0, 0, 0, 1};
constexpr Pattern kSelfTestFailed = {100, 100, 1, 200};
constexpr Pattern kPoweredOn = {100, 100, 1, 2000};
constexpr Pattern kArmed = {100, 100, 2, 2000};
constexpr Pattern kBeacon = {500, 0, 1, 2000};

Pattern patternFor(State state, bool self_test_ok) {
	switch (state) {
		case State::PoweredOn:
			return self_test_ok ? kPoweredOn : kSelfTestFailed;
		case State::Armed:
			return kArmed;
		case State::Waiting:
			return kBeacon;
		default:
			// Nobody can hear it in the air, so it saves the battery for the beacon.
			return kSilent;
	}
}

}  // namespace

bool indicatorOn(State state, bool self_test_ok, uint32_t t_us) {
	const Pattern pattern = patternFor(state, self_test_ok);
	const uint32_t position_ms = (t_us / kUsPerMs) % pattern.period_ms;
	const uint32_t beep_ms = pattern.on_ms + pattern.gap_ms;
	if (position_ms >= beep_ms * pattern.beeps) return false;
	return position_ms % beep_ms < pattern.on_ms;
}

}  // namespace flight
