#include <math.h>
#include <unity.h>

#include "flight/inertial.h"

using flight::VerticalInertial;

void setUp() {}
void tearDown() {}

static constexpr float kGravity = 9.80665f;
static constexpr float kDtS = 0.01f;
static constexpr float kPi = 3.14159265f;

/// Tests for inertial. Expected values from constant accelerations: v = a t and h = a t^2 / 2.
class TestInertial {
	public:
		static void run() {
			RUN_TEST(staysAtZeroAtRest);
			RUN_TEST(integratesThrustUpwards);
			RUN_TEST(slowsDownInFreeFall);
			RUN_TEST(worksWithTheSensorOnItsSide);
			RUN_TEST(worksWithTheSensorUpsideDown);
			RUN_TEST(turningKeepsTheVertical);
			RUN_TEST(levelStartsOver);
		}

	private:
		/// Feeds the same sample for a while.
		static void feed(VerticalInertial& inertial, float seconds, const ImuSample& sample) {
			const int steps = static_cast<int>(lroundf(seconds / kDtS));
			for (int i = 0; i < steps; i++) inertial.update(kDtS, sample);
		}

		static void staysAtZeroAtRest() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, kGravity);
			feed(inertial, 10.0f, {0.0f, 0.0f, kGravity, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, inertial.velocityMs());
			TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, inertial.heightM());
		}

		static void integratesThrustUpwards() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, kGravity);
			// 3 g measured is 2 g upwards.
			feed(inertial, 1.0f, {0.0f, 0.0f, 3.0f * kGravity, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f * kGravity, inertial.velocityMs());
			TEST_ASSERT_FLOAT_WITHIN(0.01f, kGravity, inertial.heightM());
		}

		static void slowsDownInFreeFall() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, kGravity);
			feed(inertial, 1.0f, {0.0f, 0.0f, 3.0f * kGravity, 0.0f, 0.0f, 0.0f});
			// In free fall the accelerometer reads 0: it takes 2 s to lose 2 g s of velocity.
			feed(inertial, 2.0f, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, inertial.velocityMs());
			TEST_ASSERT_FLOAT_WITHIN(0.05f, 3.0f * kGravity, inertial.heightM());
		}

		static void worksWithTheSensorOnItsSide() {
			VerticalInertial inertial;
			// As on the board: gravity mostly on x.
			inertial.level(kGravity, 0.0f, 0.0f);
			feed(inertial, 1.0f, {3.0f * kGravity, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f * kGravity, inertial.velocityMs());
		}

		static void worksWithTheSensorUpsideDown() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, -kGravity);
			feed(inertial, 1.0f, {0.0f, 0.0f, -3.0f * kGravity, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f * kGravity, inertial.velocityMs());
		}

		static void turningKeepsTheVertical() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, kGravity);
			// A quarter turn about x in 1 s, at rest. Gravity moves from z to y in the sensor frame.
			const int steps = 100;
			const float rate_rad_s = 0.5f * kPi;
			for (int i = 1; i <= steps; i++) {
				const float angle = rate_rad_s * kDtS * i;
				inertial.update(kDtS, {0.0f, kGravity * sinf(angle), kGravity * cosf(angle), rate_rad_s, 0.0f, 0.0f});
			}
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, inertial.velocityMs());
			// Lying on its side now, it still has to see upwards thrust as upwards.
			feed(inertial, 1.0f, {0.0f, 3.0f * kGravity, 0.0f, 0.0f, 0.0f, 0.0f});
			TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.0f * kGravity, inertial.velocityMs());
		}

		static void levelStartsOver() {
			VerticalInertial inertial;
			inertial.level(0.0f, 0.0f, kGravity);
			feed(inertial, 1.0f, {0.0f, 0.0f, 3.0f * kGravity, 0.0f, 0.0f, 0.0f});
			inertial.level(0.0f, 0.0f, kGravity);
			TEST_ASSERT_EQUAL_FLOAT(0.0f, inertial.velocityMs());
			TEST_ASSERT_EQUAL_FLOAT(0.0f, inertial.heightM());
		}
};

int main() {
	UNITY_BEGIN();
	TestInertial::run();
	return UNITY_END();
}
