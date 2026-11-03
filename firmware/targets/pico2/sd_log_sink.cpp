#include "sd_log_sink.h"

#include <stdio.h>

namespace {

// Slow enough for jumper wires on a breadboard. The log needs about 2.4 KB/s.
constexpr uint32_t kSckHz = SD_SCK_MHZ(12);
constexpr uint32_t kMaxSession = 99999;
// "CGS" + 5 digits + ".BIN" + terminator.
constexpr size_t kNameSize = 13;

}  // namespace

bool SdLogSink::begin() {
	spi_.setRX(miso_pin_);
	spi_.setTX(mosi_pin_);
	spi_.setSCK(sck_pin_);
	if (!card_.begin(SdSpiConfig(cs_pin_, DEDICATED_SPI, kSckHz, &spi_))) return false;

	char name[kNameSize];
	for (uint32_t session = 1; session <= kMaxSession; session++) {
		snprintf(name, sizeof(name), "CGS%05lu.BIN", static_cast<unsigned long>(session));
		if (card_.exists(name)) continue;
		if (!file_.open(name, O_WRONLY | O_CREAT | O_EXCL)) return false;
		session_ = session;
		return true;
	}
	return false;
}

bool SdLogSink::write(const uint8_t* data, size_t size) {
	return file_.isOpen() && file_.write(data, size) == size;
}

bool SdLogSink::sync() { return file_.isOpen() && file_.sync(); }
