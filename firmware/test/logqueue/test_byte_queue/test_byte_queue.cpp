#include <unity.h>

#include <thread>

#include "byte_queue.h"

void setUp() {}
void tearDown() {}

/// Tests for byte_queue: the order and the room on one thread, and the handoff between two threads.
class TestByteQueue {
	public:
		static void run() {
			RUN_TEST(startsEmpty);
			RUN_TEST(popsInTheOrderPushed);
			RUN_TEST(fillsToCapacity);
			RUN_TEST(rejectsWhatDoesNotFitWhole);
			RUN_TEST(popFreesRoom);
			RUN_TEST(peekStopsAtTheEndOfTheBuffer);
			RUN_TEST(survivesCounterWraparound);
			RUN_TEST(twoThreadsKeepEveryByteInOrder);
		}

	private:
		/// Reads and pops everything in the queue.
		static size_t drain(ByteQueue& queue, uint8_t* out) {
			size_t total = 0;
			while (queue.size() > 0) {
				const uint8_t* data;
				const size_t size = queue.peek(&data);
				for (size_t i = 0; i < size; i++) out[total + i] = data[i];
				queue.pop(size);
				total += size;
			}
			return total;
		}

		static void startsEmpty() {
			uint8_t buffer[16];
			ByteQueue queue(buffer);
			const uint8_t* data;
			TEST_ASSERT_EQUAL_size_t(16, queue.capacity());
			TEST_ASSERT_EQUAL_size_t(0, queue.size());
			TEST_ASSERT_EQUAL_size_t(0, queue.peek(&data));
		}

		static void popsInTheOrderPushed() {
			uint8_t buffer[16];
			ByteQueue queue(buffer);
			const uint8_t first[] = {1, 2, 3};
			const uint8_t second[] = {4, 5};
			TEST_ASSERT_TRUE(queue.push(first, sizeof(first)));
			TEST_ASSERT_TRUE(queue.push(second, sizeof(second)));

			uint8_t out[16];
			const uint8_t expected[] = {1, 2, 3, 4, 5};
			TEST_ASSERT_EQUAL_size_t(5, drain(queue, out));
			TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, 5);
		}

		static void fillsToCapacity() {
			uint8_t buffer[8];
			ByteQueue queue(buffer);
			const uint8_t bytes[8] = {};
			TEST_ASSERT_TRUE(queue.push(bytes, 8));
			TEST_ASSERT_EQUAL_size_t(8, queue.size());
			TEST_ASSERT_FALSE(queue.push(bytes, 1));
		}

		static void rejectsWhatDoesNotFitWhole() {
			uint8_t buffer[8];
			ByteQueue queue(buffer);
			const uint8_t bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
			TEST_ASSERT_TRUE(queue.push(bytes, 5));
			TEST_ASSERT_FALSE(queue.push(bytes, 4));
			TEST_ASSERT_EQUAL_size_t(5, queue.size());
		}

		static void popFreesRoom() {
			uint8_t buffer[8];
			ByteQueue queue(buffer);
			const uint8_t bytes[8] = {};
			queue.push(bytes, 8);
			const uint8_t* data;
			queue.peek(&data);
			queue.pop(3);
			TEST_ASSERT_TRUE(queue.push(bytes, 3));
			TEST_ASSERT_FALSE(queue.push(bytes, 1));
		}

		static void peekStopsAtTheEndOfTheBuffer() {
			uint8_t buffer[8];
			ByteQueue queue(buffer);
			const uint8_t bytes[] = {1, 2, 3, 4, 5, 6};
			const uint8_t* data;
			queue.push(bytes, 6);
			queue.peek(&data);
			queue.pop(6);

			// Starts at offset 6, so it goes around the end of the buffer.
			const uint8_t wrapped[] = {10, 11, 12, 13};
			TEST_ASSERT_TRUE(queue.push(wrapped, sizeof(wrapped)));
			TEST_ASSERT_EQUAL_size_t(2, queue.peek(&data));
			TEST_ASSERT_EQUAL_UINT8(10, data[0]);

			uint8_t out[8];
			TEST_ASSERT_EQUAL_size_t(4, drain(queue, out));
			TEST_ASSERT_EQUAL_UINT8_ARRAY(wrapped, out, 4);
		}

		static void survivesCounterWraparound() {
			// The counters are 32 bits. Moving 2^32 + 4 bytes through the queue takes them past the wrap.
			uint8_t buffer[4096];
			ByteQueue queue(buffer);
			uint8_t chunk[4096];
			for (size_t i = 0; i < sizeof(chunk); i++) chunk[i] = static_cast<uint8_t>(i);
			const uint8_t* data;
			for (uint32_t i = 0; i < (1u << 20); i++) {
				queue.push(chunk, sizeof(chunk));
				queue.peek(&data);
				queue.pop(sizeof(chunk));
			}
			const uint8_t tail[] = {7, 8, 9, 10};
			queue.push(tail, 4);
			queue.peek(&data);
			queue.pop(4);

			const uint8_t bytes[] = {1, 2, 3, 4, 5, 6};
			TEST_ASSERT_TRUE(queue.push(bytes, sizeof(bytes)));
			TEST_ASSERT_EQUAL_size_t(6, queue.size());
			uint8_t out[8];
			TEST_ASSERT_EQUAL_size_t(6, drain(queue, out));
			TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, out, 6);
		}

		static void twoThreadsKeepEveryByteInOrder() {
			// Like the two cores: one thread pushes a counting sequence and the other checks it as it pops.
			static uint8_t buffer[256];
			ByteQueue queue(buffer);
			constexpr uint32_t kTotal = 20000000;
			std::thread producer([&queue]() {
				uint8_t chunk[13];
				uint32_t next = 0;
				while (next < kTotal) {
					for (uint8_t& byte : chunk) byte = static_cast<uint8_t>(next++ % 251);
					while (!queue.push(chunk, sizeof(chunk))) std::this_thread::yield();
				}
			});

			uint32_t received = 0;
			uint32_t mismatches = 0;
			while (received < kTotal) {
				const uint8_t* data;
				const size_t size = queue.peek(&data);
				for (size_t i = 0; i < size; i++)
					if (data[i] != static_cast<uint8_t>((received + i) % 251)) mismatches++;
				queue.pop(size);
				received += static_cast<uint32_t>(size);
			}
			producer.join();
			TEST_ASSERT_EQUAL_UINT32(0, mismatches);
			TEST_ASSERT_EQUAL_UINT32(kTotal, received);
		}
};

int main() {
	UNITY_BEGIN();
	TestByteQueue::run();
	return UNITY_END();
}
