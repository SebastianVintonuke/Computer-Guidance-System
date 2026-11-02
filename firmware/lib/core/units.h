#pragma once

#include <stdint.h>

/// Conversions between units of time. The firmware works in µs.
namespace units {

constexpr uint32_t kUsPerMs = 1000;
constexpr uint32_t kUsPerS = 1000000;

}  // namespace units
