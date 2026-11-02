#include <unity.h>

#include "sensors/bmp280_model.h"

void setUp() {}
void tearDown() {}

static const bmp280::Calibration kDatasheetCalibration = {27504, 26435, -1000, 36477, -10685, 3024,
                                                          2855,  140,   -7,    15500, -14600, 6000};

/// Tests for bmp280_model. Vectors from log-format/sensors/bmp280.md
class TestBmp280Model {
	public:
		static void run() {
			RUN_TEST(temperatureVector);
			RUN_TEST(pressureVector);
			RUN_TEST(toSi);
			RUN_TEST(parseRaw20Bits);
			RUN_TEST(parseCalibrationLittleEndian);
			RUN_TEST(skippedMeasurementIsInvalid);
		}

	private:
		static void temperatureVector() {
			const int32_t t_fine = bmp280::computeTFine(519888, kDatasheetCalibration);
			TEST_ASSERT_EQUAL_INT32(128422, t_fine);
			TEST_ASSERT_EQUAL_INT32(2508, bmp280::temperatureCentiC(t_fine));
		}

		static void pressureVector() {
			TEST_ASSERT_EQUAL_UINT32(25767233u, bmp280::pressureQ24_8(415148, 128422, kDatasheetCalibration));
		}

		static void toSi() {
			const BaroRaw raw = {415148, 519888};
			const BaroSample sample = bmp280::toSi(raw, kDatasheetCalibration);
			TEST_ASSERT_FLOAT_WITHIN(0.01f, 100653.25f, sample.pressure_pa);
			TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.08f, sample.temperature_c);
		}

		static void parseRaw20Bits() {
			const uint8_t data[bmp280::kRawDataSize] = {0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00};
			const BaroRaw raw = bmp280::parseRaw(data);
			TEST_ASSERT_EQUAL_UINT32(415148, raw.pressure);
			TEST_ASSERT_EQUAL_UINT32(519888, raw.temperature);
		}

		static void parseCalibrationLittleEndian() {
			const uint8_t data[bmp280::kCalibrationSize] = {0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, 0x7D, 0x8E,
			                                                0x43, 0xD6, 0xD0, 0x0B, 0x27, 0x0B, 0x8C, 0x00,
			                                                0xF9, 0xFF, 0x8C, 0x3C, 0xF8, 0xC6, 0x70, 0x17};
			const bmp280::Calibration calibration = bmp280::parseCalibration(data);
			TEST_ASSERT_EQUAL_UINT16(27504, calibration.t1);
			TEST_ASSERT_EQUAL_INT16(26435, calibration.t2);
			TEST_ASSERT_EQUAL_INT16(-1000, calibration.t3);
			TEST_ASSERT_EQUAL_UINT16(36477, calibration.p1);
			TEST_ASSERT_EQUAL_INT16(-10685, calibration.p2);
			TEST_ASSERT_EQUAL_INT16(-7, calibration.p6);
			TEST_ASSERT_EQUAL_INT16(6000, calibration.p9);
		}

		static void skippedMeasurementIsInvalid() {
			const BaroRaw skipped = {0x80000, 0x80000};
			const BaroRaw measured = {415148, 519888};
			TEST_ASSERT_FALSE(bmp280::isValid(skipped));
			TEST_ASSERT_TRUE(bmp280::isValid(measured));
		}
};

int main() {
	UNITY_BEGIN();
	TestBmp280Model::run();
	return UNITY_END();
}
