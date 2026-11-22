#include "flight/inertial.h"

#include <math.h>

namespace flight {
namespace {

// Below this, a rotation or a vector is taken as zero.
constexpr float kTiny = 1e-9f;

}  // namespace

void VerticalInertial::level(float ax_ms2, float ay_ms2, float az_ms2) {
	velocity_ms_ = 0.0f;
	height_m_ = 0.0f;
	gravity_ms2_ = sqrtf(ax_ms2 * ax_ms2 + ay_ms2 * ay_ms2 + az_ms2 * az_ms2);
	if (gravity_ms2_ < kTiny) {
		qw_ = 1.0f;
		qx_ = qy_ = qz_ = 0.0f;
		return;
	}

	// At rest the accelerometer points up. The shortest rotation from that direction to +z.
	const float ux = ax_ms2 / gravity_ms2_, uy = ay_ms2 / gravity_ms2_, uz = az_ms2 / gravity_ms2_;
	float w = 1.0f + uz;
	float x = uy, y = -ux, z = 0.0f;
	if (w < kTiny) {
		// Upside down: any half turn about a horizontal axis.
		w = 0.0f;
		x = 1.0f;
		y = 0.0f;
	}
	const float norm = sqrtf(w * w + x * x + y * y + z * z);
	qw_ = w / norm;
	qx_ = x / norm;
	qy_ = y / norm;
	qz_ = z / norm;
}

void VerticalInertial::update(float dt_s, const ImuSample& sample) {
	// Turns the attitude by the angle the gyroscope measured, about its axis, in the sensor frame.
	const float rate = sqrtf(sample.gx * sample.gx + sample.gy * sample.gy + sample.gz * sample.gz);
	const float half_angle = 0.5f * rate * dt_s;
	if (rate > kTiny) {
		const float s = sinf(half_angle) / rate;
		const float dw = cosf(half_angle), dx = sample.gx * s, dy = sample.gy * s, dz = sample.gz * s;
		const float w = qw_ * dw - qx_ * dx - qy_ * dy - qz_ * dz;
		const float x = qw_ * dx + qx_ * dw + qy_ * dz - qz_ * dy;
		const float y = qw_ * dy - qx_ * dz + qy_ * dw + qz_ * dx;
		const float z = qw_ * dz + qx_ * dy - qy_ * dx + qz_ * dw;
		const float norm = sqrtf(w * w + x * x + y * y + z * z);
		qw_ = w / norm;
		qx_ = x / norm;
		qy_ = y / norm;
		qz_ = z / norm;
	}

	// Only the vertical component of the acceleration is needed: the z row of the rotation matrix.
	const float up_ms2 = 2.0f * (qx_ * qz_ - qw_ * qy_) * sample.ax + 2.0f * (qy_ * qz_ + qw_ * qx_) * sample.ay +
	                     (1.0f - 2.0f * (qx_ * qx_ + qy_ * qy_)) * sample.az;
	const float vertical_ms2 = up_ms2 - gravity_ms2_;

	// Trapezoid for the height, so it uses the velocity at both ends of the step.
	const float previous_velocity_ms = velocity_ms_;
	velocity_ms_ += vertical_ms2 * dt_s;
	height_m_ += 0.5f * (previous_velocity_ms + velocity_ms_) * dt_s;
}

}  // namespace flight
