#pragma once

#include <stdint.h>

/// Conversions between units. The firmware works in µs and rad.
namespace units {

constexpr uint32_t kUsPerMs = 1000;
constexpr uint32_t kUsPerS = 1000000;
constexpr uint32_t kMsPerS = 1000;
constexpr float kDegToRad = 3.14159265f / 180.0f;

}  // namespace units
