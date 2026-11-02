#include <unity.h>

#include "flight/altitude.h"

void setUp() {}
void tearDown() {}

/// Tests for altitude. Expected values computed from the formula in log-format/sensors/bmp280.md
class TestAltitude {
	public:
		static void run() {
			RUN_TEST(zeroAtReference);
			RUN_TEST(positiveAboveReference);
			RUN_TEST(negativeBelowReference);
		}

	private:
		static void zeroAtReference() {
			TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, flight::barometricAltitudeM(101325.0f, 101325.0f));
		}

		static void positiveAboveReference() {
			TEST_ASSERT_FLOAT_WITHIN(0.05f, 110.901f, flight::barometricAltitudeM(100000.0f, 101325.0f));
			TEST_ASSERT_FLOAT_WITHIN(0.05f, 540.418f, flight::barometricAltitudeM(95000.0f, 101325.0f));
		}

		static void negativeBelowReference() {
			TEST_ASSERT_TRUE(flight::barometricAltitudeM(102000.0f, 101325.0f) < 0.0f);
		}
};

int main() {
	UNITY_BEGIN();
	TestAltitude::run();
	return UNITY_END();
}
