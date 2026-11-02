#pragma once

/// The arm switch.
class IArmInput {
	public:
		virtual ~IArmInput() = default;

		/// Prepares the input for reading. Must be called before closed().
		virtual void begin() = 0;

		/// Reads the switch without debouncing it.
		///
		/// @return true if the switch is closed, which means armed. false if it is open.
		virtual bool closed() = 0;
};
