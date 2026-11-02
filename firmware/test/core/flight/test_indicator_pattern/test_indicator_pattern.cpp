#include <unity.h>

#include <initializer_list>

#include "flight/indicator_pattern.h"

using flight::indicatorOn;
using flight::State;

void setUp() {}
void tearDown() {}

/// Tests for indicator_pattern. Rhythms from docs/state-machine.md.
class TestIndicatorPattern {
	public:
		static void run() {
			RUN_TEST(failedSelfTestBeepsFast);
			RUN_TEST(poweredOnBeepsOncePerPeriod);
			RUN_TEST(armedBeepsTwicePerPeriod);
			RUN_TEST(silentInTheAir);
			RUN_TEST(waitingBeepsLongAsBeacon);
			RUN_TEST(selfTestOnlyMattersBeforeArming);
			RUN_TEST(eachSituationSoundsDifferent);
		}

	private:
		static constexpr uint32_t kUsPerMs = 1000;
		static constexpr uint32_t kPeriodMs = 2000;

		struct Sound {
				uint32_t beeps;
				uint32_t on_ms;
		};

		/// Listens for one period, from the start of a repetition.
		static Sound listen(State state, bool self_test_ok) {
			Sound sound = {0, 0};
			bool was_on = false;
			for (uint32_t t_ms = 0; t_ms < kPeriodMs; t_ms++) {
				const bool on = indicatorOn(state, self_test_ok, t_ms * kUsPerMs);
				if (on && !was_on) sound.beeps++;
				if (on) sound.on_ms++;
				was_on = on;
			}
			return sound;
		}

		static void failedSelfTestBeepsFast() {
			const Sound sound = listen(State::PoweredOn, false);
			TEST_ASSERT_EQUAL_UINT32(10, sound.beeps);
			TEST_ASSERT_EQUAL_UINT32(1000, sound.on_ms);
		}

		static void poweredOnBeepsOncePerPeriod() {
			const Sound sound = listen(State::PoweredOn, true);
			TEST_ASSERT_EQUAL_UINT32(1, sound.beeps);
			TEST_ASSERT_EQUAL_UINT32(100, sound.on_ms);
		}

		static void armedBeepsTwicePerPeriod() {
			const Sound sound = listen(State::Armed, true);
			TEST_ASSERT_EQUAL_UINT32(2, sound.beeps);
			TEST_ASSERT_EQUAL_UINT32(200, sound.on_ms);
			TEST_ASSERT_TRUE(indicatorOn(State::Armed, true, 0));
			TEST_ASSERT_FALSE(indicatorOn(State::Armed, true, 100 * kUsPerMs));
			TEST_ASSERT_TRUE(indicatorOn(State::Armed, true, 200 * kUsPerMs));
			TEST_ASSERT_FALSE(indicatorOn(State::Armed, true, 300 * kUsPerMs));
			TEST_ASSERT_TRUE(indicatorOn(State::Armed, true, kPeriodMs * kUsPerMs));
		}

		static void silentInTheAir() {
			for (State state : {State::InFlight, State::Apogee, State::Stabilization, State::Descent}) {
				TEST_ASSERT_EQUAL_UINT32(0, listen(state, true).on_ms);
			}
		}

		static void waitingBeepsLongAsBeacon() {
			const Sound sound = listen(State::Waiting, true);
			TEST_ASSERT_EQUAL_UINT32(1, sound.beeps);
			TEST_ASSERT_EQUAL_UINT32(500, sound.on_ms);
		}

		static void selfTestOnlyMattersBeforeArming() {
			TEST_ASSERT_EQUAL_UINT32(2, listen(State::Armed, false).beeps);
			TEST_ASSERT_EQUAL_UINT32(1, listen(State::Waiting, false).beeps);
			TEST_ASSERT_EQUAL_UINT32(0, listen(State::InFlight, false).beeps);
		}

		static void eachSituationSoundsDifferent() {
			const Sound failed = listen(State::PoweredOn, false);
			const Sound powered_on = listen(State::PoweredOn, true);
			const Sound armed = listen(State::Armed, true);
			const Sound beacon = listen(State::Waiting, true);
			TEST_ASSERT_NOT_EQUAL_UINT32(failed.on_ms, powered_on.on_ms);
			TEST_ASSERT_NOT_EQUAL_UINT32(powered_on.on_ms, armed.on_ms);
			TEST_ASSERT_NOT_EQUAL_UINT32(armed.on_ms, beacon.on_ms);
		}
};

int main() {
	UNITY_BEGIN();
	TestIndicatorPattern::run();
	return UNITY_END();
}
