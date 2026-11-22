#pragma once

#include <stdint.h>

// GPIO pins of the Pi Pico 2. Wiring: hardware/README.md
constexpr uint8_t kArmSwitchPin = 14;
constexpr uint8_t kBuzzerPin = 15;
constexpr uint8_t kSdMisoPin = 16;
constexpr uint8_t kSdCsPin = 17;
constexpr uint8_t kSdSckPin = 18;
constexpr uint8_t kSdMosiPin = 19;
// Each gate drives an igniter's MOSFET and its phase LED.
constexpr uint8_t kDrogueGatePin = 20;
constexpr uint8_t kMainGatePin = 21;
constexpr uint8_t kBankChargePin = 22;
constexpr uint8_t kBankVoltagePin = 26;
constexpr uint8_t kLedPin = 25;
