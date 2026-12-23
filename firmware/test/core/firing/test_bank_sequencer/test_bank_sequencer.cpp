#include <unity.h>

#include "firing/bank_sequencer.h"

using firing::BankSequencer;
using firing::Command;

void setUp() {}
void tearDown() {}

static constexpr float kEmptyV = 0.1f;
static constexpr float kFullV = 9.0f;

/// Tests for bank_sequencer. Sequences from "Firing from the bank" in docs/state-machine.md, with its default
/// parameters: 6 V to fire, 2 s of charge at most, 50 ms between the charge and the pulse, 1 s of pulse.
class TestBankSequencer {
	public:
		static void run() {
			RUN_TEST(idleDoesNothing);
			RUN_TEST(prepareCharges);
			RUN_TEST(firesAChargedBankAfterCuttingTheCharge);
			RUN_TEST(waitsForTheCharge);
			RUN_TEST(firesAnywayAfterTheLongestWait);
			RUN_TEST(chargesAgainAfterThePulseWhenPrepared);
			RUN_TEST(doesNotChargeAfterThePulseWhenNotPrepared);
			RUN_TEST(mainWaitsForTheDrogueAndARecharge);
			RUN_TEST(bothAtOnceFireDrogueFirst);
			RUN_TEST(eachChannelFiresOnce);
			RUN_TEST(neverChargeAndGateTogether);
			RUN_TEST(stopsChargingAfterTheLastFiring);
			RUN_TEST(finishStopsChargingAndDropsPending);
			RUN_TEST(finishLetsAPulseEnd);
			RUN_TEST(ignoresUnknownChannels);
			RUN_TEST(worksAcrossClockWrap);
		}

	private:
		static uint32_t ms(uint32_t value) { return value * 1000; }

		static bool anyGate(const Command& command) { return command.gate[0] || command.gate[1]; }

		static void assertOff(const Command& command) {
			TEST_ASSERT_FALSE(command.charge);
			TEST_ASSERT_FALSE(anyGate(command));
		}

		static void idleDoesNothing() {
			BankSequencer bank;
			assertOff(bank.update(0, kEmptyV));
			assertOff(bank.update(ms(10000), kFullV));
		}

		static void prepareCharges() {
			BankSequencer bank;
			bank.prepare();
			const Command command = bank.update(0, kEmptyV);
			TEST_ASSERT_TRUE(command.charge);
			TEST_ASSERT_FALSE(anyGate(command));
		}

		static void firesAChargedBankAfterCuttingTheCharge() {
			BankSequencer bank;
			bank.prepare();
			bank.update(0, kFullV);
			bank.request(0);
			assertOff(bank.update(ms(100), kFullV));
			assertOff(bank.update(ms(149), kFullV));
			const Command pulse = bank.update(ms(150), kFullV);
			TEST_ASSERT_TRUE(pulse.gate[0]);
			TEST_ASSERT_FALSE(pulse.gate[1]);
			TEST_ASSERT_FALSE(pulse.charge);
			TEST_ASSERT_TRUE(bank.update(ms(1149), kEmptyV).gate[0]);
			TEST_ASSERT_FALSE(bank.update(ms(1150), kEmptyV).gate[0]);
			TEST_ASSERT_TRUE(bank.fired(0));
		}

		static void waitsForTheCharge() {
			BankSequencer bank;
			bank.request(0);
			TEST_ASSERT_TRUE(bank.update(0, kEmptyV).charge);
			TEST_ASSERT_TRUE(bank.update(ms(200), 5.9f).charge);
			assertOff(bank.update(ms(250), 6.0f));
			TEST_ASSERT_TRUE(bank.update(ms(300), 6.0f).gate[0]);
		}

		static void firesAnywayAfterTheLongestWait() {
			// With the 9 V battery cut or the ADC broken, trying beats not opening.
			BankSequencer bank;
			bank.request(0);
			TEST_ASSERT_TRUE(bank.update(0, kEmptyV).charge);
			TEST_ASSERT_TRUE(bank.update(ms(1999), kEmptyV).charge);
			assertOff(bank.update(ms(2000), kEmptyV));
			TEST_ASSERT_TRUE(bank.update(ms(2050), kEmptyV).gate[0]);
		}

		static void chargesAgainAfterThePulseWhenPrepared() {
			BankSequencer bank;
			bank.prepare();
			bank.request(0);
			bank.update(0, kFullV);
			bank.update(ms(50), kFullV);
			const Command after = bank.update(ms(1050), kEmptyV);
			TEST_ASSERT_FALSE(anyGate(after));
			TEST_ASSERT_TRUE(after.charge);
		}

		static void doesNotChargeAfterThePulseWhenNotPrepared() {
			BankSequencer bank;
			bank.request(0);
			bank.update(0, kFullV);
			bank.update(ms(50), kFullV);
			assertOff(bank.update(ms(1050), kEmptyV));
		}

		static void mainWaitsForTheDrogueAndARecharge() {
			BankSequencer bank;
			bank.prepare();
			bank.request(0);
			bank.update(0, kFullV);
			bank.update(ms(50), kFullV);
			// The main is asked for during the drogue's pulse.
			bank.request(1);
			const Command during = bank.update(ms(500), kEmptyV);
			TEST_ASSERT_TRUE(during.gate[0]);
			TEST_ASSERT_FALSE(during.gate[1]);
			// The drogue's pulse ends, and the bank charges for the main.
			TEST_ASSERT_TRUE(bank.update(ms(1050), kEmptyV).charge);
			TEST_ASSERT_TRUE(bank.update(ms(1300), 5.0f).charge);
			assertOff(bank.update(ms(1400), kFullV));
			const Command main = bank.update(ms(1450), kFullV);
			TEST_ASSERT_TRUE(main.gate[1]);
			TEST_ASSERT_FALSE(main.gate[0]);
		}

		static void bothAtOnceFireDrogueFirst() {
			BankSequencer bank;
			bank.request(1);
			bank.request(0);
			bank.update(0, kFullV);
			const Command first = bank.update(ms(50), kFullV);
			TEST_ASSERT_TRUE(first.gate[0]);
			TEST_ASSERT_FALSE(first.gate[1]);
		}

		static void eachChannelFiresOnce() {
			BankSequencer bank;
			bank.request(0);
			bank.update(0, kFullV);
			bank.update(ms(50), kFullV);
			bank.update(ms(1050), kEmptyV);
			bank.request(0);
			for (uint32_t t = 1060; t < 10000; t += 10) TEST_ASSERT_FALSE(bank.update(ms(t), kFullV).gate[0]);
		}

		static void neverChargeAndGateTogether() {
			BankSequencer bank;
			bank.prepare();
			bank.request(0);
			bank.request(1);
			for (uint32_t t = 0; t < 10000; t++) {
				const float volts = (t % 700 < 300) ? kEmptyV : kFullV;
				const Command command = bank.update(ms(t), volts);
				TEST_ASSERT_FALSE(command.charge && anyGate(command));
				TEST_ASSERT_FALSE(command.gate[0] && command.gate[1]);
			}
			TEST_ASSERT_TRUE(bank.fired(0));
			TEST_ASSERT_TRUE(bank.fired(1));
		}

		static void finishStopsChargingAndDropsPending() {
			BankSequencer bank;
			bank.prepare();
			bank.request(1);
			bank.update(0, kEmptyV);
			bank.finish();
			for (uint32_t t = 1; t < 5000; t += 10) assertOff(bank.update(ms(t), kFullV));
			TEST_ASSERT_FALSE(bank.fired(1));
		}

		static void finishLetsAPulseEnd() {
			BankSequencer bank;
			bank.request(0);
			bank.update(0, kFullV);
			bank.update(ms(50), kFullV);
			bank.finish();
			TEST_ASSERT_TRUE(bank.update(ms(500), kEmptyV).gate[0]);
			assertOff(bank.update(ms(1050), kEmptyV));
			TEST_ASSERT_TRUE(bank.fired(0));
		}

		static void ignoresUnknownChannels() {
			BankSequencer bank;
			bank.request(-1);
			bank.request(2);
			assertOff(bank.update(0, kFullV));
			assertOff(bank.update(ms(100), kFullV));
		}

		static void worksAcrossClockWrap() {
			BankSequencer bank;
			const uint32_t start = UINT32_MAX - ms(20);
			bank.request(0);
			bank.update(start, kFullV);
			TEST_ASSERT_FALSE(bank.update(start + ms(49), kFullV).gate[0]);
			TEST_ASSERT_TRUE(bank.update(start + ms(50), kFullV).gate[0]);
		}

		static void stopsChargingAfterTheLastFiring() {
			BankSequencer bank;
			bank.prepare();
			bank.request(0);
			bank.request(1);
			uint32_t t = 0;
			while (!bank.fired(1) && t < 10000) bank.update(ms(t++), kFullV);
			TEST_ASSERT_TRUE(bank.fired(1));
			for (; t < 20000; t += 10) assertOff(bank.update(ms(t), kEmptyV));
		}
};

int main() {
	UNITY_BEGIN();
	TestBankSequencer::run();
	return UNITY_END();
}
