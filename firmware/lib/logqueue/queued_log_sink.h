#pragma once

#include <atomic>

#include "byte_queue.h"
#include "log_sink_port.h"

/// ILogSink implementation that queues the bytes in RAM, so that whoever logs never waits for the storage.
///
/// It splits the work between two cores. The one that logs calls begin(), write() and sync(), and those
/// never block. The other one calls pump() in a loop, and pump() moves the bytes to the real storage, in
/// blocks. If the storage is so slow that the queue fills up, write() drops whole writes, so records are
/// lost without the logging core slowing down.
class QueuedLogSink : public ILogSink {
	public:
		/// Size of the blocks pump() writes to the storage: one sector of a card.
		static constexpr size_t kBlockSize = 512;

		/// @param storage Where the bytes end up. Only pump() uses it after begin(). Must outlive this
		/// object.
		/// @param queue Where the bytes wait. Must outlive this object.
		QueuedLogSink(ILogSink& storage, ByteQueue& queue) : storage_(storage), queue_(queue) {}

		/// Opens the storage. It is the only call that waits for it, because the header needs its session
		/// number. pump() does nothing until it succeeds.
		///
		/// @return true if the storage opened, false otherwise.
		bool begin() override;

		/// Queues bytes for the storage, without waiting.
		///
		/// @param data Bytes to queue.
		/// @param size Number of bytes to queue.
		/// @return true if they were queued, false if the log is not open, the queue is full or the storage
		///         has failed. Nothing is queued then.
		bool write(const uint8_t* data, size_t size) override;

		/// Asks pump() to make everything queued so far survive a power cut, without waiting for it.
		///
		/// @return true if the log is open and the storage has not failed, false otherwise.
		bool sync() override;

		/// @return The session number of the storage.
		uint32_t sessionNumber() const override { return session_; }

		/// Moves the queued bytes to the storage. Call it in a loop from the core that owns the storage.
		///
		/// It only writes whole blocks, unless a sync was asked for: then it writes everything and syncs the
		/// storage.
		void pump();

		/// @return Number of bytes write() has dropped because the queue was full.
		uint32_t droppedBytes() const { return dropped_bytes_.load(std::memory_order_relaxed); }

	private:
		ILogSink& storage_;
		ByteQueue& queue_;
		uint32_t session_ = 0;
		std::atomic<bool> open_{false};
		std::atomic<bool> sync_requested_{false};
		std::atomic<bool> storage_ok_{true};
		std::atomic<uint32_t> dropped_bytes_{0};
};
