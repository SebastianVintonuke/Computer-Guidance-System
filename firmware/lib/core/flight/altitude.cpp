#include "flight/altitude.h"

#include <math.h>

#include "generated_constants.h"

namespace flight {

float barometricAltitudeM(float pressure_pa, float p0_pa) {
	return constants::physics::kBarometricScaleM *
	       (1.0f - powf(pressure_pa / p0_pa, 1.0f / constants::physics::kBarometricExponentDivisor));
}

}  // namespace flight
