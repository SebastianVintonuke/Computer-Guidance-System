#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "crc8.h"
#include "flight_log.h"
#include "memory_log_sink.h"

using cgslog::FlightLog;
using cgslog::LogSetup;
using flight::Reason;
using flight::State;

void setUp() {}
void tearDown() {}

/// Tests for flight_log. Layouts from section 9 of log-format/SPEC.md
class TestFlightLog {
	public:
		static void run() {
			RUN_TEST(headerFillsFourSectors);
			RUN_TEST(headerDeclaresFullRates);
			RUN_TEST(headerDeclaresSetup);
			RUN_TEST(headerWithoutBarometer);
			RUN_TEST(headerConvertsRegisterFields);
			RUN_TEST(beginFailsIfSinkFails);
			RUN_TEST(beginSyncsHeader);
			RUN_TEST(recordsAreRejectedBeforeBegin);
			RUN_TEST(imuRecordMatchesSpecExample);
			RUN_TEST(baroRecord);
			RUN_TEST(stateRecord);
			RUN_TEST(statusRecord);
			RUN_TEST(calibRecordRoundsPressure);
			RUN_TEST(healthFollowsSink);
		}

	private:
		static constexpr size_t kHeaderSize = 2048;

		static LogSetup setup() {
			LogSetup log_setup = {};
			log_setup.fw_name = "cgs";
			log_setup.fw_version = "0.1.0";
			log_setup.fw_git = "8b7076f";
			log_setup.fw_target = "pico2";
			log_setup.imu_address = 0x68;
			log_setup.imu_mount = "+X+Y+Z";
			log_setup.baro_address = 0x76;
			log_setup.baro_calibration = {27504, 26435, -1000, 36477, -10685, 3024,
			                              2855,  140,   -7,    15500, -14600, 6000};
			return log_setup;
		}

		static const char* jsonOf(const MemoryLogSink& sink) {
			return reinterpret_cast<const char*>(sink.bytes + 8);
		}

		static void assertRecord(const MemoryLogSink& sink, const uint8_t* expected, size_t size) {
			TEST_ASSERT_EQUAL_size_t(kHeaderSize + size, sink.size);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sink.bytes + kHeaderSize, size);
		}

		static void headerFillsFourSectors() {
			MemoryLogSink sink;
			FlightLog log(sink);
			TEST_ASSERT_TRUE(log.begin(setup()));
			TEST_ASSERT_EQUAL_size_t(kHeaderSize, sink.size);
			TEST_ASSERT_EQUAL_HEX8(0x00, sink.bytes[6]);
			TEST_ASSERT_EQUAL_HEX8(0x08, sink.bytes[7]);
		}

		static void assertDeclaresRate(const char* json, uint32_t period_us) {
			char expected[32];
			snprintf(expected, sizeof(expected), "\"rate_hz\":%lu,", 1000000UL / period_us);
			TEST_ASSERT_NOT_NULL_MESSAGE(strstr(json, expected), expected);
		}

		static void headerDeclaresFullRates() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			const char* json = jsonOf(sink);
			const flight::Rates full = flight::ratesFor(State::Armed);
			assertDeclaresRate(json, full.imu_period_us);
			assertDeclaresRate(json, full.baro_period_us);
			assertDeclaresRate(json, full.status_period_us);
		}

		static void headerDeclaresSetup() {
			MemoryLogSink sink;
			sink.session = 42;
			FlightLog log(sink);
			log.begin(setup());
			const char* json = jsonOf(sink);
			TEST_ASSERT_NOT_NULL(strstr(json, "\"session\":{\"boot\":42}"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"git\":\"8b7076f\""));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"addr\":104"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"addr\":118"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"mount\":\"+X+Y+Z\""));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"T\":[27504,26435,-1000]"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"P\":[36477,-10685,3024,2855,140,-7,15500,-14600,6000]"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"landed_accel_tolerance_g\":0.2"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"main_alt_m\":150"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"LAUNCH_NOT_CONFIRMED\"]"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"confirm_alt_m\":10"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"use_baro\":true"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"baro0\""));
		}

		static void headerWithoutBarometer() {
			LogSetup log_setup = setup();
			log_setup.has_baro = false;
			log_setup.flight_config.use_baro = false;
			MemoryLogSink sink;
			FlightLog log(sink);
			TEST_ASSERT_TRUE(log.begin(log_setup));
			const char* json = jsonOf(sink);
			TEST_ASSERT_NULL(strstr(json, "\"baro0\""));
			TEST_ASSERT_NULL(strstr(json, "\"addr\":118"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"imu0\""));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"use_baro\":false"));
		}

		static void headerConvertsRegisterFields() {
			LogSetup log_setup = setup();
			log_setup.imu_config.accel_range = mpu6050::AccelRange::G4;
			log_setup.imu_config.gyro_range = mpu6050::GyroRange::Dps500;
			log_setup.baro_config.pressure_oversampling = bmp280::Oversampling::X16;
			log_setup.baro_config.temperature_oversampling = bmp280::Oversampling::X2;
			log_setup.baro_config.filter = bmp280::Filter::Off;

			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(log_setup);
			const char* json = jsonOf(sink);
			TEST_ASSERT_NOT_NULL(strstr(json, "\"accel_fs_g\":4"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"gyro_fs_dps\":500"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"osrs_p\":16"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"osrs_t\":2"));
			TEST_ASSERT_NOT_NULL(strstr(json, "\"filter\":0"));
		}

		static void beginFailsIfSinkFails() {
			MemoryLogSink closed;
			closed.begin_result = false;
			FlightLog closed_log(closed);
			TEST_ASSERT_FALSE(closed_log.begin(setup()));

			MemoryLogSink full;
			full.write_result = false;
			FlightLog full_log(full);
			TEST_ASSERT_FALSE(full_log.begin(setup()));
		}

		static void beginSyncsHeader() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			TEST_ASSERT_EQUAL_INT(1, sink.sync_count);
		}

		static void recordsAreRejectedBeforeBegin() {
			MemoryLogSink sink;
			FlightLog log(sink);
			TEST_ASSERT_FALSE(log.logImu(1, ImuRaw{}));
			TEST_ASSERT_EQUAL_size_t(0, sink.size);
		}

		static void imuRecordMatchesSpecExample() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			TEST_ASSERT_TRUE(log.logImu(1000000, ImuRaw{0, 0, 2048, 0, 0, 164}));
			const uint8_t expected[] = {0xA5, 0x01, 0x40, 0x42, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00,
			                            0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0xA4, 0x00, 0x4E};
			assertRecord(sink, expected, sizeof(expected));
		}

		static void baroRecord() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			TEST_ASSERT_TRUE(log.logBaro(0x04030201, BaroRaw{0x000655AC, 0x0007EED0}));
			const uint8_t payload[] = {0x02, 0x01, 0x02, 0x03, 0x04, 0xAC, 0x55,
			                           0x06, 0x00, 0xD0, 0xEE, 0x07, 0x00};
			const uint8_t expected_size = 2 + 12 + 1;
			TEST_ASSERT_EQUAL_size_t(kHeaderSize + expected_size, sink.size);
			TEST_ASSERT_EQUAL_HEX8(0xA5, sink.bytes[kHeaderSize]);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, sink.bytes + kHeaderSize + 1, sizeof(payload));
			TEST_ASSERT_EQUAL_HEX8(cgslog::crc8(payload, sizeof(payload)), sink.bytes[kHeaderSize + 14]);
		}

		static void stateRecord() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			TEST_ASSERT_TRUE(log.logState(1, State::Armed, State::InFlight, Reason::LaunchBaro));
			const uint8_t payload[] = {0x03, 0x01, 0x00, 0x00, 0x00, 0x01, 0x02, 0x04};
			TEST_ASSERT_EQUAL_size_t(kHeaderSize + 10, sink.size);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, sink.bytes + kHeaderSize + 1, sizeof(payload));
			TEST_ASSERT_EQUAL_HEX8(cgslog::crc8(payload, sizeof(payload)), sink.bytes[kHeaderSize + 9]);
		}

		static void statusRecord() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			TEST_ASSERT_TRUE(log.logStatus(1, -2, cgslog::StatusFlags{true, false, true, false}));
			const uint8_t payload[] = {0x04, 0x01, 0x00, 0x00, 0x00, 0xFE, 0xFF, 0xFF, 0xFF, 0x05};
			TEST_ASSERT_EQUAL_size_t(kHeaderSize + 12, sink.size);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, sink.bytes + kHeaderSize + 1, sizeof(payload));
			TEST_ASSERT_EQUAL_HEX8(cgslog::crc8(payload, sizeof(payload)), sink.bytes[kHeaderSize + 11]);
		}

		static void calibRecordRoundsPressure() {
			MemoryLogSink sink;
			FlightLog log(sink);
			log.begin(setup());
			mpu6050::GyroBias bias;
			bias.gx = -1;
			bias.gy = 2;
			bias.gz = 3;
			TEST_ASSERT_TRUE(log.logCalib(1, bias, 101325.6f));
			const uint8_t payload[] = {0x05, 0x01, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x02,
			                           0x00, 0x03, 0x00, 0xCE, 0x8B, 0x01, 0x00};
			TEST_ASSERT_EQUAL_size_t(kHeaderSize + 17, sink.size);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, sink.bytes + kHeaderSize + 1, sizeof(payload));
			TEST_ASSERT_EQUAL_HEX8(cgslog::crc8(payload, sizeof(payload)), sink.bytes[kHeaderSize + 16]);
		}

		static void healthFollowsSink() {
			MemoryLogSink sink;
			FlightLog log(sink);
			TEST_ASSERT_FALSE(log.healthy());
			log.begin(setup());
			TEST_ASSERT_TRUE(log.healthy());
			sink.write_result = false;
			TEST_ASSERT_FALSE(log.logImu(1, ImuRaw{}));
			TEST_ASSERT_FALSE(log.healthy());
		}
};

int main() {
	UNITY_BEGIN();
	TestFlightLog::run();
	return UNITY_END();
}
