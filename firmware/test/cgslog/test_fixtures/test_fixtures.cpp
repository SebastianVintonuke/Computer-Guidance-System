#include <stdio.h>
#include <unity.h>

#include "flight_log.h"
#include "memory_log_sink.h"

using cgslog::FlightLog;
using cgslog::LogSetup;
using flight::Reason;
using flight::State;

void setUp() {}
void tearDown() {}

/// Generates log-format/fixtures: the reference files the decoder is validated against.
///
/// The expected values are written by hand here, not read back from the log. `pio test` runs from
/// firmware/, so the output path is relative to it.
class TestFixtures {
	public:
		static void run() {
			RUN_TEST(minimal);
			RUN_TEST(truncated);
			RUN_TEST(corrupt);
		}

	private:
		static constexpr size_t kHeaderSize = 2048;
		static constexpr const char* kDir = "../log-format/fixtures/";

		static constexpr const char* kImuJson =
			"{\"stream\":\"imu0\",\"t\":1000000,\"ax\":0,\"ay\":0,\"az\":2048,\"gx\":0,\"gy\":0,\"gz\":164}";
		static constexpr const char* kBaroJson =
			"{\"stream\":\"baro0\",\"t\":1010000,\"p_raw\":415148,\"t_raw\":519888}";
		static constexpr const char* kStateJson =
			"{\"stream\":\"state\",\"t\":1020000,\"from\":0,\"to\":1,\"reason\":1}";
		static constexpr const char* kStatusJson =
			"{\"stream\":\"status\",\"t\":1030000,\"alt_cm\":-125,\"flags\":7}";
		static constexpr const char* kCalibJson =
			"{\"stream\":\"calib\",\"t\":1040000,\"gx_bias\":165,\"gy_bias\":-2,\"gz_bias\":3,\"p0_pa\":"
			"101325}";

		// Its own values, so that adjusting the firmware's defaults does not change the reference files.
		static flight::Config flightConfig() {
			flight::Config config;
			config.arm_debounce_ms = 200;
			config.calib_ms = 2000;
			config.launch_g = 3.0f;
			config.launch_ms = 100;
			config.launch_alt_m = 20.0f;
			config.apogee_lockout_ms = 3000;
			config.apogee_drop_m = 2.0f;
			config.apogee_samples = 5;
			config.apogee_timeout_ms = 25000;
			config.main_alt_m = 150.0f;
			config.main_delay_ms = 1000;
			config.main_samples = 5;
			config.main_timeout_ms = 30000;
			config.landed_alt_m = 2.0f;
			config.landed_window_ms = 5000;
			config.landed_accel_tolerance_g = 0.2f;
			config.landed_timeout_ms = 600000;
			return config;
		}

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
			log_setup.flight_config = flightConfig();
			return log_setup;
		}

		static void beginLog(FlightLog& log, MemoryLogSink& sink) {
			sink.session = 42;
			TEST_ASSERT_TRUE(log.begin(setup()));
			TEST_ASSERT_EQUAL_size_t(kHeaderSize, sink.size);
		}

		static void logImu(FlightLog& log) {
			TEST_ASSERT_TRUE(log.logImu(1000000, ImuRaw{0, 0, 2048, 0, 0, 164}));
		}

		static void logBaro(FlightLog& log) {
			TEST_ASSERT_TRUE(log.logBaro(1010000, BaroRaw{415148, 519888}));
		}

		static void logState(FlightLog& log) {
			TEST_ASSERT_TRUE(log.logState(1020000, State::PoweredOn, State::Armed, Reason::ArmSwitchOn));
		}

		static void logStatus(FlightLog& log) {
			TEST_ASSERT_TRUE(log.logStatus(1030000, -125, cgslog::StatusFlags{true, true, true, false}));
		}

		// gx_bias contains the sync byte, so a decoder cannot treat every 0xA5 as the start of a record.
		static void logCalib(FlightLog& log) {
			mpu6050::GyroBias bias;
			bias.gx = 165;
			bias.gy = -2;
			bias.gz = 3;
			TEST_ASSERT_TRUE(log.logCalib(1040000, bias, 101325.0f));
		}

		static void writeBin(const char* name, const uint8_t* bytes, size_t size) {
			char path[128];
			snprintf(path, sizeof(path), "%s%s.BIN", kDir, name);
			FILE* file = fopen(path, "wb");
			TEST_ASSERT_NOT_NULL_MESSAGE(file, path);
			TEST_ASSERT_EQUAL_size_t(size, fwrite(bytes, 1, size, file));
			fclose(file);
		}

		static void writeExpected(const char* name, const char* const* records, size_t count,
		                          size_t discarded_bytes, size_t incomplete_tail_bytes) {
			char path[128];
			snprintf(path, sizeof(path), "%s%s.expected.json", kDir, name);
			FILE* file = fopen(path, "w");
			TEST_ASSERT_NOT_NULL_MESSAGE(file, path);

			fprintf(file, "{\n  \"format_version\": 1,\n  \"header_size\": %zu,\n  \"session\": 42,\n",
			        kHeaderSize);
			fprintf(file, "  \"discarded_bytes\": %zu,\n  \"incomplete_tail_bytes\": %zu,\n", discarded_bytes,
			        incomplete_tail_bytes);
			fprintf(file, "  \"records\": [\n");
			for (size_t i = 0; i < count; i++)
				fprintf(file, "    %s%s\n", records[i], i + 1 < count ? "," : "");
			fprintf(file, "  ]\n}\n");
			fclose(file);
		}

		static void minimal() {
			MemoryLogSink sink;
			FlightLog log(sink);
			beginLog(log, sink);
			logImu(log);
			logBaro(log);
			logState(log);
			logStatus(log);
			logCalib(log);
			writeBin("minimal", sink.bytes, sink.size);

			const char* const records[] = {kImuJson, kBaroJson, kStateJson, kStatusJson, kCalibJson};
			writeExpected("minimal", records, 5, 0, 0);
		}

		static void truncated() {
			MemoryLogSink sink;
			FlightLog log(sink);
			beginLog(log, sink);
			logImu(log);
			logBaro(log);
			logState(log);
			logStatus(log);
			logCalib(log);

			// The calib record takes 17 bytes: 9 of them stay, as if the power had been cut.
			writeBin("truncated", sink.bytes, sink.size - 8);

			const char* const records[] = {kImuJson, kBaroJson, kStateJson, kStatusJson};
			writeExpected("truncated", records, 4, 0, 9);
		}

		static void corrupt() {
			MemoryLogSink sink;
			FlightLog log(sink);
			beginLog(log, sink);
			logImu(log);

			// Garbage with false starts: a sync byte before a valid id, and sync bytes before invalid ones.
			const uint8_t garbage[] = {0x00, 0xFF, 0xA5, 0x01, 0x12, 0xA5, 0xA5, 0x7F};
			TEST_ASSERT_TRUE(sink.write(garbage, sizeof(garbage)));
			logBaro(log);

			// A state record, 10 bytes long, with an invalid CRC.
			logState(log);
			sink.bytes[sink.size - 1] ^= 0xFF;

			logStatus(log);
			logCalib(log);
			writeBin("corrupt", sink.bytes, sink.size);

			const char* const records[] = {kImuJson, kBaroJson, kStatusJson, kCalibJson};
			writeExpected("corrupt", records, 4, sizeof(garbage) + 10, 0);
		}
};

int main() {
	UNITY_BEGIN();
	TestFixtures::run();
	return UNITY_END();
}
