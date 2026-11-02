#pragma once

#include <stdint.h>

// Raw counts in the sensor frame, as logged.
struct ImuRaw {
		int16_t ax, ay, az;
		int16_t gx, gy, gz;
};

struct BaroRaw {
		uint32_t pressure;
		uint32_t temperature;
};

// SI units, in the sensor frame.
struct ImuSample {
		float ax, ay, az;  // m/s^2
		float gx, gy, gz;  // rad/s
};

struct BaroSample {
		float pressure_pa;
		float temperature_c;
};
