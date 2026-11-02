#pragma once

/// What tells the people around the rocket how it is, such as a buzzer. It knows nothing about flight
/// states: it only turns on and off, and core/flight/indicator_pattern decides when.
class IIndicator {
	public:
		virtual ~IIndicator() = default;

		/// Prepares the indicator and leaves it off.
		virtual void begin() = 0;

		/// Turns the indicator on or off. It must return at once. It can be called on every loop, even with
		/// the same value.
		///
		/// @param on true to turn it on, false to turn it off.
		virtual void set(bool on) = 0;
};
