#include "byte_queue.h"

#include <string.h>

bool ByteQueue::push(const uint8_t* data, size_t size) {
	const uint32_t head = head_.load(std::memory_order_relaxed);
	const uint32_t tail = tail_.load(std::memory_order_acquire);
	if (size > capacity() - (head - tail)) return false;

	const uint32_t offset = head & mask_;
	const size_t first = size < capacity() - offset ? size : capacity() - offset;
	memcpy(buffer_ + offset, data, first);
	memcpy(buffer_, data + first, size - first);
	// Publishes the bytes copied above.
	head_.store(head + static_cast<uint32_t>(size), std::memory_order_release);
	return true;
}

size_t ByteQueue::peek(const uint8_t** data) const {
	const uint32_t tail = tail_.load(std::memory_order_relaxed);
	const uint32_t used = head_.load(std::memory_order_acquire) - tail;
	const uint32_t offset = tail & mask_;
	*data = buffer_ + offset;
	return used < capacity() - offset ? used : capacity() - offset;
}

void ByteQueue::pop(size_t size) {
	// Releases the room only after the consumer is done reading it.
	tail_.store(tail_.load(std::memory_order_relaxed) + static_cast<uint32_t>(size),
	            std::memory_order_release);
}

size_t ByteQueue::size() const {
	return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_acquire);
}
