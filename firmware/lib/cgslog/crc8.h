#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cgslog {

/// Computes the CRC-8/SMBUS of a block of bytes: polynomial 0x07, initial value 0x00, no reflection
/// and no final XOR.
///
/// @param data Bytes to process.
/// @param size Number of bytes to process.
/// @return The CRC.
uint8_t crc8(const uint8_t* data, size_t size);

}  // namespace cgslog
