#pragma once

/// Top-level orchestrator of the firmware. Each board provides its own implementation.
class IMainController {
	public:
		virtual ~IMainController() = default;

		/// Starts the hardware and the subsystems being orchestrated.
		///
		/// Must be called once, before update(). A subsystem that fails to start does not abort
		/// startup: the controller decides how to keep running without it.
		virtual void begin() = 0;

		/// Runs one pass of the main loop: does the work that is due and returns.
		///
		/// Must be called repeatedly. It does not wait for work that is not due yet.
		virtual void update() = 0;
};
