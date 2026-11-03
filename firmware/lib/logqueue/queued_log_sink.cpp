#include "queued_log_sink.h"

bool QueuedLogSink::begin() {
	if (!storage_.begin()) return false;
	session_ = storage_.sessionNumber();
	// Hands the storage over to pump().
	open_.store(true, std::memory_order_release);
	return true;
}

bool QueuedLogSink::write(const uint8_t* data, size_t size) {
	if (!open_.load(std::memory_order_relaxed) || !storage_ok_.load(std::memory_order_relaxed)) return false;
	if (queue_.push(data, size)) return true;
	dropped_bytes_.fetch_add(static_cast<uint32_t>(size), std::memory_order_relaxed);
	return false;
}

bool QueuedLogSink::sync() {
	if (!open_.load(std::memory_order_relaxed)) return false;
	// After the bytes it covers, which push() already published.
	sync_requested_.store(true, std::memory_order_release);
	return storage_ok_.load(std::memory_order_relaxed);
}

void QueuedLogSink::pump() {
	if (!open_.load(std::memory_order_acquire)) return;

	// Before measuring the queue, so that the bytes queued before the request are in the measure.
	const bool sync_requested = sync_requested_.exchange(false, std::memory_order_acquire);
	const size_t queued = queue_.size();
	size_t pending = sync_requested ? queued : queued / kBlockSize * kBlockSize;

	bool ok = true;
	while (pending > 0) {
		const uint8_t* data;
		size_t size = queue_.peek(&data);
		if (size > pending) size = pending;
		if (size > kBlockSize) size = kBlockSize;
		ok = storage_.write(data, size) && ok;
		// Dropped even if the write failed, so that a broken storage cannot stall the queue.
		queue_.pop(size);
		pending -= size;
	}
	if (sync_requested) ok = storage_.sync() && ok;
	if (!ok) storage_ok_.store(false, std::memory_order_relaxed);
}
