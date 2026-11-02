#include "serial_log_sink.h"

namespace {

constexpr uint32_t kConnectPollMs = 10;
// A reader needs a moment to put the port in raw mode, and a brief open is not a reader at all.
constexpr uint32_t kConnectSettleMs = 200;

}  // namespace

bool SerialLogSink::begin() {
	const uint32_t start_ms = millis();
	bool was_open = false;
	uint32_t open_since_ms = 0;
	while (millis() - start_ms < connect_timeout_ms_) {
		const bool is_open = static_cast<bool>(serial_);
		if (is_open && !was_open) open_since_ms = millis();
		was_open = is_open;
		if (is_open && millis() - open_since_ms >= kConnectSettleMs) {
			open_ = true;
			return true;
		}
		delay(kConnectPollMs);
	}
	return false;
}

bool SerialLogSink::write(const uint8_t* data, size_t size) {
	return open_ && serial_.write(data, size) == size;
}

bool SerialLogSink::sync() {
	if (!open_) return false;
	serial_.flush();
	return static_cast<bool>(serial_);
}
