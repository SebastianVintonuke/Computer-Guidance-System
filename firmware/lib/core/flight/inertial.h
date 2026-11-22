#pragma once

#include "sensors/types.h"

namespace flight {

/// Vertical velocity and height from the IMU alone, without a barometer.
///
/// level() takes the direction of gravity from the accelerometer at rest. From then on, update() turns the
/// attitude with the gyroscope, takes the acceleration to the vertical and integrates it. The error grows with
/// time, so it is meant for the few seconds from launch to apogee. The gyroscope must have its bias removed.
class VerticalInertial {
	public:
		/// Starts at rest: velocity and height 0, with up opposite to gravity.
		///
		/// @param ax_ms2 Acceleration measured at rest on the x axis of the sensor, in m/s^2.
		/// @param ay_ms2 Same on the y axis.
		/// @param az_ms2 Same on the z axis.
		void level(float ax_ms2, float ay_ms2, float az_ms2);

		/// Integrates one IMU sample.
		///
		/// @param dt_s Time since the previous sample, in s.
		/// @param sample Acceleration and angular velocity, in the sensor frame, with the gyro bias removed.
		void update(float dt_s, const ImuSample& sample);

		/// @return The vertical velocity since level(), in m/s. Positive upwards.
		float velocityMs() const { return velocity_ms_; }

		/// @return The height since level(), in m.
		float heightM() const { return height_m_; }

	private:
		// Attitude from the sensor frame to a frame with z up, as a unit quaternion.
		float qw_ = 1.0f, qx_ = 0.0f, qy_ = 0.0f, qz_ = 0.0f;
		// What the accelerometer read at rest. Using it instead of the standard value cancels the accelerometer's
		// error along the vertical.
		float gravity_ms2_ = 0.0f;
		float velocity_ms_ = 0.0f;
		float height_m_ = 0.0f;
};

}  // namespace flight
