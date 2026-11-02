#pragma once

#include "sensors/types.h"

class IBarometer {
	public:
		virtual ~IBarometer() = default;

		/// Prepares the sensor for reading.
		///
		/// Must succeed before calling read().
		///
		/// @return true if the sensor is ready, false if it could not be initialized.
		virtual bool begin() = 0;

		/// Reads the latest measurement from the sensor.
		///
		/// @param[out] raw Receives the measurement in raw counts. Left unchanged on failure.
		/// @return true if raw was filled, false if the read failed or no valid measurement is
		///         available yet.
		virtual bool read(BaroRaw& raw) = 0;
};
