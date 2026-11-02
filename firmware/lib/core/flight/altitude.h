#pragma once

namespace flight {

/// Computes the barometric altitude above a reference point.
///
/// Spec: log-format/sensors/bmp280.md
///
/// @param pressure_pa Measured pressure in Pa.
/// @param p0_pa Pressure at the reference point in Pa.
/// @return The altitude above the reference point in m. Negative below it.
float barometricAltitudeM(float pressure_pa, float p0_pa);

}  // namespace flight
