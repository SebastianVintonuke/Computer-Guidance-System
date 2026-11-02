#include "crc8.h"

#include "generated_constants.h"

namespace cgslog {

uint8_t crc8(const uint8_t* data, size_t size) {
	uint8_t crc = 0x00;
	for (size_t i = 0; i < size; i++) {
		crc ^= data[i];
		for (int bit = 0; bit < 8; bit++) {
			crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ constants::log_format::kCrc8Polynomial)
			                   : static_cast<uint8_t>(crc << 1);
		}
	}
	return crc;
}

}  // namespace cgslog
