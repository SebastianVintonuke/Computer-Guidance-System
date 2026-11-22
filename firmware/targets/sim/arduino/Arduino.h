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
// The ADC reads 0: nothing in the simulation has an analog voltage.
void analogReadResolution(int bits);
int analogRead(uint8_t pin);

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

/// Sets what the arm input pin reads.
///
/// @param grounded true if the pin is connected to GND: switch closed, or plug in.
void setArmPinGrounded(bool grounded);

/// Counts how many times a pin went from low to high.
///
/// @param pin The pin.
/// @return The count so far.
uint32_t risingEdges(uint8_t pin);

}  // namespace sim
