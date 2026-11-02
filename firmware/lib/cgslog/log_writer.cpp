#include "log_writer.h"

#include <string.h>

#include "crc8.h"
#include "generated_constants.h"

namespace cgslog {
namespace {

using constants::log_format::kFormatVersion;
using constants::log_format::kMagic;
using constants::log_format::kPreambleSize;
using constants::log_format::kSectorSize;
using constants::log_format::kSyncByte;

constexpr size_t kVersionOffset = sizeof(kMagic) - 1;
constexpr size_t kHeaderSizeOffset = kVersionOffset + sizeof(uint16_t);
constexpr size_t kMaxHeaderSize = UINT16_MAX / kSectorSize * kSectorSize;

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
	memcpy(preamble, kMagic, kVersionOffset);
	putU16(preamble + kVersionOffset, kFormatVersion);
	putU16(preamble + kHeaderSizeOffset, static_cast<uint16_t>(header_size));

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
