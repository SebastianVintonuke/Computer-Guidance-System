#include "flight/altitude.h"

#include <math.h>

namespace flight {

float barometricAltitudeM(float pressure_pa, float p0_pa) {
	return 44330.0f * (1.0f - powf(pressure_pa / p0_pa, 1.0f / 5.255f));
}

}  // namespace flight
