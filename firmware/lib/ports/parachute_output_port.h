#pragma once

#include <stdint.h>

/// The output that opens one parachute. It hides the mechanism, such as a pyrotechnic charge or a servo.
///
/// There is one per parachute. It only carries out the order: the state machine decides when.
class IParachuteOutput {
	public:
		virtual ~IParachuteOutput() = default;

		/// Prepares the output and leaves it inactive. It must not act on the parachute.
		///
		/// Must succeed before calling deploy() or update().
		///
		/// @return true if the output is ready, false otherwise. Arming is not possible if it fails.
		virtual bool begin() = 0;

		/// The flight is confirmed, so a deploy() may come: gets ready, for example by charging a capacitor bank.
		/// Nothing must reach the parachute yet.
		///
		/// @param now_us Current time.
		virtual void prepare(uint32_t now_us) = 0;

		/// Starts opening the parachute. It must return at once, because the flight goes on meanwhile.
		///
		/// Only the first call has an effect.
		///
		/// @param now_us Current time.
		virtual void deploy(uint32_t now_us) = 0;

		/// The flight is over: no deploy() will come. Leaves the output safe, for example by stopping a charge.
		///
		/// @param now_us Current time.
		virtual void finish(uint32_t now_us) = 0;

		/// Carries on with what takes time, such as ending the pulse of a charge. Call it on every loop.
		///
		/// @param now_us Current time.
		virtual void update(uint32_t now_us) = 0;
};
