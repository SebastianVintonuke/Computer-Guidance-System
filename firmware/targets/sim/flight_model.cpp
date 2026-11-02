#include "flight_model.h"

#include <math.h>

namespace {

constexpr double kStepS = 0.001;
constexpr double kGravityMs2 = 9.80665;

// An invented rocket. It reaches about 400 m, and it comes down at about 20 m/s with the drogue and at
// about 6 m/s with the main parachute.
constexpr double kLiftoffS = 15.0;
constexpr double kMassKg = 1.2;
constexpr double kThrustN = 80.0;
constexpr double kThrustRampS = 0.05;
constexpr double kBurnS = 1.8;
constexpr double kBodyDragKgPerM = 0.001;
constexpr double kDrogueDragKgPerM = 0.03;
constexpr double kMainDragKgPerM = 0.33;
constexpr double kChuteOpeningS = 0.5;
constexpr double kImpactS = 0.05;
constexpr double kTipOverS = 0.6;

constexpr double kBurnVibrationMs2 = 5.0;
constexpr double kRollPerVelocity = 0.1;  // rad/s per m/s, from the fins.
constexpr double kChuteSwingRadS = 0.5;
constexpr double kChuteSwingHz = 0.7;
constexpr double kChuteTwistRadS = 1.0;
constexpr double kTwoPi = 6.283185307179586;
constexpr double kQuarterTurn = kTwoPi / 4.0;

double thrustN(double since_ignition_s) {
	if (since_ignition_s < 0.0 || since_ignition_s > kBurnS) return 0.0;
	if (since_ignition_s < kThrustRampS) return kThrustN * since_ignition_s / kThrustRampS;
	if (since_ignition_s > kBurnS - kThrustRampS)
		return kThrustN * (kBurnS - since_ignition_s) / kThrustRampS;
	return kThrustN;
}

// A parachute pulls more and more until it is fully open.
double chuteDragKgPerM(double full_drag_kg_per_m, double t_s, double deployed_s) {
	if (deployed_s < 0.0) return 0.0;
	const double opening = (t_s - deployed_s) / kChuteOpeningS;
	return full_drag_kg_per_m * (opening < 1.0 ? opening : 1.0);
}

}  // namespace

void FlightModel::advanceTo(double t_s) {
	while (t_s_ + kStepS <= t_s) step();
}

void FlightModel::deployDrogue() {
	if (drogue_s_ < 0.0) drogue_s_ = t_s_;
}

void FlightModel::deployMain() {
	if (main_s_ >= 0.0) return;
	main_s_ = t_s_;
	main_altitude_m_ = altitude_m_;
}

BodyMotion FlightModel::motion() const {
	BodyMotion motion;
	switch (phase_) {
		case Phase::OnRail:
			motion.az = kGravityMs2;
			break;
		case Phase::Flying: {
			motion.az = accel_ms2_ + kGravityMs2;
			const bool under_chute = drogue_s_ >= 0.0 || main_s_ >= 0.0;
			if (under_chute) {
				const double swing = sin(kTwoPi * kChuteSwingHz * t_s_) * kChuteSwingRadS;
				motion.gx = swing;
				motion.gy = swing / 2.0;
				motion.gz = kChuteTwistRadS;
			} else {
				motion.gz = velocity_ms_ * kRollPerVelocity;
			}
			if (t_s_ - kLiftoffS < kBurnS) motion.vibration_ms2 = kBurnVibrationMs2;
			break;
		}
		case Phase::Landed: {
			const double since_impact_s = t_s_ - landing_s_ - kImpactS;
			if (since_impact_s < 0.0) {
				motion.az = impact_ms2_ + kGravityMs2;
			} else if (since_impact_s < kTipOverS) {
				// Falls on its side around its y axis, so what holds it up goes from +z to -x.
				const double angle = kQuarterTurn * since_impact_s / kTipOverS;
				motion.az = kGravityMs2 * cos(angle);
				motion.ax = -kGravityMs2 * sin(angle);
				motion.gy = kQuarterTurn / kTipOverS;
			} else {
				motion.ax = -kGravityMs2;
			}
			break;
		}
	}
	return motion;
}

double FlightModel::liftoffS() const { return kLiftoffS; }

void FlightModel::step() {
	t_s_ += kStepS;
	switch (phase_) {
		case Phase::OnRail:
			if (flyingAccelMs2() > 0.0) phase_ = Phase::Flying;
			break;
		case Phase::Flying: {
			accel_ms2_ = flyingAccelMs2();
			const double previous_velocity_ms = velocity_ms_;
			velocity_ms_ += accel_ms2_ * kStepS;
			altitude_m_ += velocity_ms_ * kStepS;
			if (apogee_s_ < 0.0 && previous_velocity_ms > 0.0 && velocity_ms_ <= 0.0) {
				apogee_s_ = t_s_;
				apogee_m_ = altitude_m_;
			}
			if (altitude_m_ <= 0.0) {
				phase_ = Phase::Landed;
				landing_s_ = t_s_;
				landing_speed_ms_ = fabs(velocity_ms_);
				impact_ms2_ = landing_speed_ms_ / kImpactS;
				altitude_m_ = 0.0;
				velocity_ms_ = 0.0;
				accel_ms2_ = 0.0;
			}
			break;
		}
		case Phase::Landed:
			break;
	}
}

double FlightModel::flyingAccelMs2() const {
	const double drag_kg_per_m = kBodyDragKgPerM + chuteDragKgPerM(kDrogueDragKgPerM, t_s_, drogue_s_) +
	                             chuteDragKgPerM(kMainDragKgPerM, t_s_, main_s_);
	const double drag_n = -drag_kg_per_m * velocity_ms_ * fabs(velocity_ms_);
	return (thrustN(t_s_ - kLiftoffS) + drag_n) / kMassKg - kGravityMs2;
}
