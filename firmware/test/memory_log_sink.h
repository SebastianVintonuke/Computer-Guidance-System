#pragma once

#include <string.h>

#include "log_sink_port.h"

/// ILogSink that keeps the bytes in memory, for tests. Each write can be made to fail.
class MemoryLogSink : public ILogSink {
	public:
		static constexpr size_t kCapacity = 8192;

		bool begin() override {
			begin_count++;
			return begin_result;
		}

		bool write(const uint8_t* data, size_t count) override {
			write_count++;
			if (!write_result || size + count > kCapacity) return false;
			memcpy(bytes + size, data, count);
			size += count;
			return true;
		}

		bool sync() override {
			sync_count++;
			return sync_result;
		}

		uint32_t sessionNumber() const override { return session; }

		uint8_t bytes[kCapacity] = {};
		size_t size = 0;
		int begin_count = 0;
		int write_count = 0;
		int sync_count = 0;
		bool begin_result = true;
		bool write_result = true;
		bool sync_result = true;
		uint32_t session = 1;
};
