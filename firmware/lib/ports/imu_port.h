#pragma once

#include "sensors/types.h"

class IImu {
	public:
		virtual ~IImu() = default;

		/// Prepares the sensor for reading.
		///
		/// Must succeed before calling read().
		///
		/// @return true if the sensor is ready, false if it could not be initialized.
		virtual bool begin() = 0;

		/// Reads the latest sample from the sensor.
		///
		/// @param[out] raw Receives the sample in raw counts. Left unchanged on failure.
		/// @return true if raw was filled, false if the read failed.
		virtual bool read(ImuRaw& raw) = 0;
};
