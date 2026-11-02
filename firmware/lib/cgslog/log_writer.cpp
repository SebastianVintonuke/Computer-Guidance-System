#include "log_writer.h"

#include <string.h>

#include "crc8.h"

namespace cgslog {
namespace {

constexpr uint16_t kFormatVersion = 1;
constexpr size_t kPreambleSize = 8;
constexpr size_t kSectorSize = 512;
constexpr size_t kMaxHeaderSize = 0xFFFF / kSectorSize * kSectorSize;
constexpr uint8_t kSyncByte = 0xA5;

void putU16(uint8_t* out, uint16_t value) {
	out[0] = static_cast<uint8_t>(value & 0xFF);
	out[1] = static_cast<uint8_t>(value >> 8);
}

}  // namespace

bool LogWriter::open() {
	open_ = sink_.begin();
	header_written_ = false;
	last_ok_ = open_;
	return open_;
}

bool LogWriter::writeHeader(const char* json, size_t size) {
	if (!open_ || header_written_) return false;

	// The JSON is followed by at least one 0x00, its terminator.
	const size_t header_size = (kPreambleSize + size + kSectorSize) / kSectorSize * kSectorSize;
	if (header_size > kMaxHeaderSize) return false;

	uint8_t preamble[kPreambleSize];
	memcpy(preamble, "CGSL", 4);
	putU16(preamble + 4, kFormatVersion);
	putU16(preamble + 6, static_cast<uint16_t>(header_size));

	last_ok_ =
		sink_.write(preamble, sizeof(preamble)) && sink_.write(reinterpret_cast<const uint8_t*>(json), size);

	const uint8_t padding[kSectorSize] = {};
	size_t remaining = header_size - kPreambleSize - size;
	while (last_ok_ && remaining > 0) {
		const size_t chunk = remaining < sizeof(padding) ? remaining : sizeof(padding);
		last_ok_ = sink_.write(padding, chunk);
		remaining -= chunk;
	}

	header_written_ = last_ok_;
	return last_ok_;
}

bool LogWriter::writeRecord(uint8_t stream_id, const void* payload, size_t size) {
	if (!header_written_ || stream_id == 0 || stream_id == 255 || size > kMaxPayloadSize) return false;

	uint8_t record[kMaxPayloadSize + 3];
	record[0] = kSyncByte;
	record[1] = stream_id;
	memcpy(record + 2, payload, size);
	record[2 + size] = crc8(record + 1, size + 1);

	last_ok_ = sink_.write(record, size + 3);
	return last_ok_;
}

bool LogWriter::sync() {
	if (!open_) return false;
	const bool synced = sink_.sync();
	// A successful sync says nothing about the records that failed before it.
	if (!synced) last_ok_ = false;
	return synced;
}

}  // namespace cgslog
