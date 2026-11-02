#pragma once

#include <stddef.h>
#include <stdint.h>

// The part of the Arduino API the drivers use, so they compile on the PC without changes. Time is
// virtual: it only moves when the simulation or delay() moves it.

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int OUTPUT = 3;

uint32_t micros();
uint32_t millis();
void delay(uint32_t ms);
void pinMode(uint8_t pin, int mode);
int digitalRead(uint8_t pin);
void digitalWrite(uint8_t pin, int value);

/// Only there so that SerialLogSink compiles. The simulation does not use it: it has no reader.
class HardwareSerial {
	public:
		explicit operator bool() const { return false; }
		size_t write(const uint8_t*, size_t) { return 0; }
		void flush() {}
};

/// Controls of the simulation over the fake Arduino.
namespace sim {

/// Moves the virtual time forward.
///
/// @param us Time to move forward.
void advanceTime(uint32_t us);

/// Sets the position of the arm switch.
///
/// @param closed true if the switch is closed.
void setArmSwitch(bool closed);

/// Counts how many times a pin went from low to high.
///
/// @param pin The pin.
/// @return The count so far.
uint32_t risingEdges(uint8_t pin);

}  // namespace sim
