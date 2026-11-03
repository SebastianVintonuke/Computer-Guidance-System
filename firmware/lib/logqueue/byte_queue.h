#pragma once

#include <stddef.h>
#include <stdint.h>

#include <atomic>

/// Ring buffer of bytes between one producer and one consumer, which may run on different cores.
///
/// Only the producer calls push(), and only the consumer calls peek() and pop(). Neither side waits for the
/// other: each one owns one counter, and atomics publish the bytes.
class ByteQueue {
	public:
		/// @param buffer Storage of the queue. Its size must be a power of two. Must outlive this object.
		template <size_t N>
		explicit ByteQueue(uint8_t (&buffer)[N]) : buffer_(buffer), mask_(N - 1) {
			static_assert(N > 1 && (N & (N - 1)) == 0, "the size of a ByteQueue must be a power of two");
		}

		/// Appends all the bytes, or none if they do not fit. Only the producer calls it.
		///
		/// @param data Bytes to append.
		/// @param size Number of bytes to append.
		/// @return true if they were appended, false if there was not enough room.
		bool push(const uint8_t* data, size_t size);

		/// Finds the oldest bytes that are contiguous in the buffer. Only the consumer calls it.
		///
		/// @param[out] data Where those bytes start.
		/// @return How many bytes start at data, which may be fewer than size().
		size_t peek(const uint8_t** data) const;

		/// Drops the oldest bytes, after they were read with peek(). Only the consumer calls it.
		///
		/// @param size Number of bytes to drop. At most what the last peek() returned.
		void pop(size_t size);

		/// @return Number of bytes in the queue.
		size_t size() const;

		/// @return Largest number of bytes the queue holds.
		size_t capacity() const { return mask_ + 1; }

	private:
		uint8_t* buffer_;
		uint32_t mask_;
		// Both count every byte ever pushed or popped. They wrap around together, so their difference is
		// always the number of bytes in the queue.
		std::atomic<uint32_t> head_{0};
		std::atomic<uint32_t> tail_{0};
};
