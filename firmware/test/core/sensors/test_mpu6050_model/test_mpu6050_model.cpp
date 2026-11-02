#include <unity.h>

#include "sensors/mpu6050_model.h"

void setUp() {}
void tearDown() {}

/// Tests for mpu6050_model. Vectors from log-format/sensors/mpu6050.md
class TestMpu6050Model {
	public:
		static void run() {
			RUN_TEST(accelOneG);
			RUN_TEST(accelSaturated);
			RUN_TEST(notSaturated);
			RUN_TEST(gyro);
			RUN_TEST(gyroWithBias);
			RUN_TEST(otherRanges);
			RUN_TEST(parseBigEndianSkipsTemperature);
			RUN_TEST(gyroBiasFromSiRoundsToCounts);
		}

	private:
		static void gyroBiasFromSiRoundsToCounts() {
			const mpu6050::GyroBias bias =
				mpu6050::gyroBiasFromSi(0.1745329f, -0.1745329f, 0.0f, mpu6050::Config{});
			TEST_ASSERT_EQUAL_INT16(164, bias.gx);
			TEST_ASSERT_EQUAL_INT16(-164, bias.gy);
			TEST_ASSERT_EQUAL_INT16(0, bias.gz);

			mpu6050::Config config;
			config.gyro_range = mpu6050::GyroRange::Dps250;
			TEST_ASSERT_EQUAL_INT16(131, mpu6050::gyroBiasFromSi(0.0174533f, 0.0f, 0.0f, config).gx);
		}

		static void accelOneG() {
			const ImuRaw raw = {0, 0, 2048, 0, 0, 0};
			TEST_ASSERT_FLOAT_WITHIN(1e-4f, 9.80665f, mpu6050::toSi(raw, mpu6050::Config{}).az);
		}

		static void accelSaturated() {
			const ImuRaw raw = {-32768, 0, 0, 0, 0, 0};
			TEST_ASSERT_FLOAT_WITHIN(1e-2f, -156.9064f, mpu6050::toSi(raw, mpu6050::Config{}).ax);
			TEST_ASSERT_TRUE(mpu6050::isSaturated(raw));
		}

		static void notSaturated() {
			const ImuRaw raw = {100, -100, 2048, 1, 2, 3};
			TEST_ASSERT_FALSE(mpu6050::isSaturated(raw));
		}

		static void gyro() {
			const ImuRaw raw = {0, 0, 0, 0, 0, 164};
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.1745329f, mpu6050::toSi(raw, mpu6050::Config{}).gz);
		}

		static void gyroWithBias() {
			const ImuRaw raw = {0, 0, 0, 0, 0, 168};
			mpu6050::GyroBias bias;
			bias.gz = 4;
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.1745329f, mpu6050::toSi(raw, mpu6050::Config{}, bias).gz);
		}

		static void otherRanges() {
			mpu6050::Config config;
			config.accel_range = mpu6050::AccelRange::G2;
			config.gyro_range = mpu6050::GyroRange::Dps250;
			const ImuRaw raw = {16384, 0, 0, 131, 0, 0};
			const ImuSample sample = mpu6050::toSi(raw, config);
			TEST_ASSERT_FLOAT_WITHIN(1e-4f, 9.80665f, sample.ax);
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.0174533f, sample.gx);
		}

		static void parseBigEndianSkipsTemperature() {
			const uint8_t data[mpu6050::kRawDataSize] = {0x01, 0x02, 0xFF, 0xFE, 0x08, 0x00, 0xAA,
			                                             0xBB, 0x00, 0x01, 0x80, 0x00, 0x00, 0xA4};
			const ImuRaw raw = mpu6050::parseRaw(data);
			TEST_ASSERT_EQUAL_INT16(0x0102, raw.ax);
			TEST_ASSERT_EQUAL_INT16(-2, raw.ay);
			TEST_ASSERT_EQUAL_INT16(2048, raw.az);
			TEST_ASSERT_EQUAL_INT16(1, raw.gx);
			TEST_ASSERT_EQUAL_INT16(-32768, raw.gy);
			TEST_ASSERT_EQUAL_INT16(164, raw.gz);
		}
};

int main() {
	UNITY_BEGIN();
	TestMpu6050Model::run();
	return UNITY_END();
}
