#include <string.h>
#include <unity.h>

#include "log_writer.h"
#include "memory_log_sink.h"

using cgslog::LogWriter;

void setUp() {}
void tearDown() {}

/// Tests for log_writer. Layout from sections 2 and 5 of log-format/SPEC.md
class TestLogWriter {
	public:
		static void run() {
			RUN_TEST(headerLayout);
			RUN_TEST(headerSizeRoundsUpToSectors);
			RUN_TEST(headerNeedsOpenLog);
			RUN_TEST(headerOnlyOnce);
			RUN_TEST(headerTooLargeIsRejected);
			RUN_TEST(failedHeaderLeavesItUnwritten);
			RUN_TEST(successfulSyncDoesNotHideFailedWrite);
			RUN_TEST(recordLayout);
			RUN_TEST(recordIsOneWrite);
			RUN_TEST(recordNeedsHeader);
			RUN_TEST(reservedIdsAreRejected);
			RUN_TEST(largestPayloadIsAccepted);
			RUN_TEST(tooLargePayloadIsRejected);
			RUN_TEST(openFailsIfSinkFails);
			RUN_TEST(healthFollowsLastOperation);
			RUN_TEST(syncReachesSink);
			RUN_TEST(syncNeedsOpenLog);
		}

	private:
		static uint16_t headerSizeOf(const MemoryLogSink& sink) {
			return static_cast<uint16_t>(sink.bytes[6] | (sink.bytes[7] << 8));
		}

		static void headerLayout() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			TEST_ASSERT_TRUE(writer.open());
			TEST_ASSERT_TRUE(writer.writeHeader("{\"a\":1}", 7));

			TEST_ASSERT_EQUAL_MEMORY("CGSL", sink.bytes, 4);
			TEST_ASSERT_EQUAL_HEX8(1, sink.bytes[4]);
			TEST_ASSERT_EQUAL_HEX8(0, sink.bytes[5]);
			TEST_ASSERT_EQUAL_HEX8(0x00, sink.bytes[6]);
			TEST_ASSERT_EQUAL_HEX8(0x02, sink.bytes[7]);
			TEST_ASSERT_EQUAL_MEMORY("{\"a\":1}", sink.bytes + 8, 7);
			TEST_ASSERT_EQUAL_size_t(512, sink.size);
			for (size_t i = 15; i < 512; i++) TEST_ASSERT_EQUAL_HEX8(0x00, sink.bytes[i]);
		}

		static void headerSizeRoundsUpToSectors() {
			// The preamble takes 8 bytes and the terminator 1, so 503 bytes of JSON fill a sector exactly.
			char json[2048];
			memset(json, 'x', sizeof(json));
			const struct {
					size_t json_size;
					uint16_t header_size;
			} cases[] = {{0, 512}, {503, 512}, {504, 1024}, {1015, 1024}, {1016, 1536}};

			for (const auto& c : cases) {
				MemoryLogSink sink;
				LogWriter writer(sink);
				writer.open();
				TEST_ASSERT_TRUE(writer.writeHeader(json, c.json_size));
				TEST_ASSERT_EQUAL_UINT16(c.header_size, headerSizeOf(sink));
				TEST_ASSERT_EQUAL_size_t(c.header_size, sink.size);
				TEST_ASSERT_EQUAL_HEX8(0x00, sink.bytes[8 + c.json_size]);
			}
		}

		static void headerNeedsOpenLog() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			TEST_ASSERT_FALSE(writer.writeHeader("{}", 2));
			TEST_ASSERT_EQUAL_size_t(0, sink.size);
		}

		static void headerOnlyOnce() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			TEST_ASSERT_TRUE(writer.writeHeader("{}", 2));
			TEST_ASSERT_FALSE(writer.writeHeader("{}", 2));
			TEST_ASSERT_EQUAL_size_t(512, sink.size);
		}

		static void headerTooLargeIsRejected() {
			// 65024 is the largest multiple of 512 that fits in 16 bits.
			static char json[65024];
			memset(json, 'x', sizeof(json));
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			TEST_ASSERT_FALSE(writer.writeHeader(json, 65024 - 8));
			TEST_ASSERT_EQUAL_size_t(0, sink.size);
		}

		static void failedHeaderLeavesItUnwritten() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			sink.write_result = false;
			TEST_ASSERT_FALSE(writer.writeHeader("{}", 2));
			TEST_ASSERT_FALSE(writer.healthy());
			const uint8_t payload[] = {1};
			sink.write_result = true;
			TEST_ASSERT_FALSE(writer.writeRecord(1, payload, sizeof(payload)));
		}

		static void successfulSyncDoesNotHideFailedWrite() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const uint8_t payload[] = {1};
			sink.write_result = false;
			writer.writeRecord(1, payload, sizeof(payload));
			TEST_ASSERT_TRUE(writer.sync());
			TEST_ASSERT_FALSE(writer.healthy());
		}

		static void recordLayout() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const uint8_t payload[] = {'2', '3', '4', '5', '6', '7', '8', '9'};
			TEST_ASSERT_TRUE(writer.writeRecord('1', payload, sizeof(payload)));

			// The CRC covers the id and the payload, so these bytes are the spec's check value.
			const uint8_t expected[] = {0xA5, '1', '2', '3', '4', '5', '6', '7', '8', '9', 0xF4};
			TEST_ASSERT_EQUAL_size_t(512 + sizeof(expected), sink.size);
			TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sink.bytes + 512, sizeof(expected));
		}

		static void recordIsOneWrite() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const int writes_before = sink.write_count;
			const uint8_t payload[16] = {};
			writer.writeRecord(1, payload, sizeof(payload));
			TEST_ASSERT_EQUAL_INT(writes_before + 1, sink.write_count);
		}

		static void recordNeedsHeader() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			const uint8_t payload[] = {1};
			TEST_ASSERT_FALSE(writer.writeRecord(1, payload, sizeof(payload)));
			TEST_ASSERT_EQUAL_size_t(0, sink.size);
		}

		static void reservedIdsAreRejected() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const uint8_t payload[] = {1};
			TEST_ASSERT_FALSE(writer.writeRecord(0, payload, sizeof(payload)));
			TEST_ASSERT_FALSE(writer.writeRecord(255, payload, sizeof(payload)));
			TEST_ASSERT_TRUE(writer.writeRecord(254, payload, sizeof(payload)));
		}

		static void largestPayloadIsAccepted() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const uint8_t payload[LogWriter::kMaxPayloadSize] = {};
			TEST_ASSERT_TRUE(writer.writeRecord(1, payload, sizeof(payload)));
			TEST_ASSERT_EQUAL_size_t(512 + sizeof(payload) + 3, sink.size);
		}

		static void tooLargePayloadIsRejected() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			writer.writeHeader("{}", 2);
			const uint8_t payload[LogWriter::kMaxPayloadSize + 1] = {};
			TEST_ASSERT_FALSE(writer.writeRecord(1, payload, sizeof(payload)));
			TEST_ASSERT_EQUAL_size_t(512, sink.size);
		}

		static void openFailsIfSinkFails() {
			MemoryLogSink sink;
			sink.begin_result = false;
			LogWriter writer(sink);
			TEST_ASSERT_FALSE(writer.open());
			TEST_ASSERT_FALSE(writer.healthy());
		}

		static void healthFollowsLastOperation() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			TEST_ASSERT_FALSE(writer.healthy());
			writer.open();
			TEST_ASSERT_FALSE(writer.healthy());
			writer.writeHeader("{}", 2);
			TEST_ASSERT_TRUE(writer.healthy());

			const uint8_t payload[] = {1};
			sink.write_result = false;
			TEST_ASSERT_FALSE(writer.writeRecord(1, payload, sizeof(payload)));
			TEST_ASSERT_FALSE(writer.healthy());

			sink.write_result = true;
			TEST_ASSERT_TRUE(writer.writeRecord(1, payload, sizeof(payload)));
			TEST_ASSERT_TRUE(writer.healthy());

			sink.sync_result = false;
			TEST_ASSERT_FALSE(writer.sync());
			TEST_ASSERT_FALSE(writer.healthy());
		}

		static void syncReachesSink() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			writer.open();
			TEST_ASSERT_TRUE(writer.sync());
			TEST_ASSERT_EQUAL_INT(1, sink.sync_count);
		}

		static void syncNeedsOpenLog() {
			MemoryLogSink sink;
			LogWriter writer(sink);
			TEST_ASSERT_FALSE(writer.sync());
			TEST_ASSERT_EQUAL_INT(0, sink.sync_count);
		}
};

int main() {
	UNITY_BEGIN();
	TestLogWriter::run();
	return UNITY_END();
}
