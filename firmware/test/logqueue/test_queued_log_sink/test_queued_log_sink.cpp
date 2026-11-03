#include <unity.h>

#include "memory_log_sink.h"
#include "queued_log_sink.h"

void setUp() {}
void tearDown() {}

/// Tests for queued_log_sink, with pump() called on the same thread.
class TestQueuedLogSink {
	public:
		static void run() {
			RUN_TEST(beginOpensStorageAndTakesItsSession);
			RUN_TEST(failedBeginLeavesItClosed);
			RUN_TEST(writeNeedsBegin);
			RUN_TEST(writeDoesNotTouchStorage);
			RUN_TEST(pumpWaitsForAWholeBlock);
			RUN_TEST(pumpWritesWholeBlocksOnly);
			RUN_TEST(syncWritesEverythingAndSyncsStorage);
			RUN_TEST(fullQueueDropsWholeWrites);
			RUN_TEST(failedStorageIsReported);
			RUN_TEST(bytesArriveInOrderAcrossTheBufferEnd);
		}

	private:
		static constexpr size_t kBlock = QueuedLogSink::kBlockSize;

		static void beginOpensStorageAndTakesItsSession() {
			MemoryLogSink storage;
			storage.session = 42;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			TEST_ASSERT_TRUE(sink.begin());
			TEST_ASSERT_EQUAL_INT(1, storage.begin_count);
			TEST_ASSERT_EQUAL_UINT32(42, sink.sessionNumber());
		}

		static void failedBeginLeavesItClosed() {
			MemoryLogSink storage;
			storage.begin_result = false;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			const uint8_t byte = 1;
			TEST_ASSERT_FALSE(sink.begin());
			TEST_ASSERT_FALSE(sink.write(&byte, 1));
			TEST_ASSERT_FALSE(sink.sync());
		}

		static void writeNeedsBegin() {
			MemoryLogSink storage;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			const uint8_t byte = 1;
			TEST_ASSERT_FALSE(sink.write(&byte, 1));
			TEST_ASSERT_EQUAL_size_t(0, queue.size());
		}

		static void writeDoesNotTouchStorage() {
			MemoryLogSink storage;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[kBlock] = {};
			TEST_ASSERT_TRUE(sink.write(bytes, sizeof(bytes)));
			TEST_ASSERT_TRUE(sink.sync());
			TEST_ASSERT_EQUAL_INT(0, storage.write_count);
			TEST_ASSERT_EQUAL_INT(0, storage.sync_count);
		}

		static void pumpWaitsForAWholeBlock() {
			MemoryLogSink storage;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[kBlock - 1] = {};
			sink.write(bytes, sizeof(bytes));
			sink.pump();
			TEST_ASSERT_EQUAL_INT(0, storage.write_count);
			TEST_ASSERT_EQUAL_size_t(kBlock - 1, queue.size());
		}

		static void pumpWritesWholeBlocksOnly() {
			MemoryLogSink storage;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[2 * kBlock + 10] = {};
			sink.write(bytes, sizeof(bytes));
			sink.pump();
			TEST_ASSERT_EQUAL_INT(2, storage.write_count);
			TEST_ASSERT_EQUAL_size_t(2 * kBlock, storage.size);
			TEST_ASSERT_EQUAL_size_t(10, queue.size());
			TEST_ASSERT_EQUAL_INT(0, storage.sync_count);
		}

		static void syncWritesEverythingAndSyncsStorage() {
			MemoryLogSink storage;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[] = {1, 2, 3};
			sink.write(bytes, sizeof(bytes));
			sink.sync();
			sink.pump();
			TEST_ASSERT_EQUAL_size_t(3, storage.size);
			TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, storage.bytes, 3);
			TEST_ASSERT_EQUAL_INT(1, storage.sync_count);

			// The request is served once.
			sink.pump();
			TEST_ASSERT_EQUAL_INT(1, storage.sync_count);
		}

		static void fullQueueDropsWholeWrites() {
			MemoryLogSink storage;
			uint8_t buffer[1024];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[1000] = {};
			TEST_ASSERT_TRUE(sink.write(bytes, 1000));
			TEST_ASSERT_FALSE(sink.write(bytes, 30));
			TEST_ASSERT_TRUE(sink.write(bytes, 24));
			TEST_ASSERT_EQUAL_size_t(1024, queue.size());
			TEST_ASSERT_EQUAL_UINT32(30, sink.droppedBytes());
		}

		static void failedStorageIsReported() {
			MemoryLogSink storage;
			storage.write_result = false;
			uint8_t buffer[2048];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			const uint8_t bytes[kBlock] = {};
			sink.write(bytes, sizeof(bytes));
			sink.pump();

			// The failed bytes leave the queue, so that it cannot stall.
			TEST_ASSERT_EQUAL_size_t(0, queue.size());
			TEST_ASSERT_FALSE(sink.write(bytes, 1));
			TEST_ASSERT_FALSE(sink.sync());
		}

		static void bytesArriveInOrderAcrossTheBufferEnd() {
			MemoryLogSink storage;
			uint8_t buffer[1024];
			ByteQueue queue(buffer);
			QueuedLogSink sink(storage, queue);
			sink.begin();
			uint8_t bytes[700];
			for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = static_cast<uint8_t>(i * 7);
			for (int round = 0; round < 6; round++) {
				TEST_ASSERT_TRUE(sink.write(bytes, sizeof(bytes)));
				sink.sync();
				sink.pump();
			}
			TEST_ASSERT_EQUAL_size_t(6 * sizeof(bytes), storage.size);
			for (int round = 0; round < 6; round++)
				TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, storage.bytes + round * sizeof(bytes), sizeof(bytes));
		}
};

int main() {
	UNITY_BEGIN();
	TestQueuedLogSink::run();
	return UNITY_END();
}
