#include "flight_model.h"

#include <math.h>

namespace {

constexpr double kStepS = 0.001;
constexpr double kGravityMs2 = 9.80665;

// The final rocket, from the team's OpenRocket model (Modelo LASC v1): an H68 motor, 2.285 kg at liftoff and 180 g of
// propellant. It reaches about 211 m at 7.85 s, and comes down at 13 m/s with the drogue and at 7.8 m/s with both
// parachutes. The model flies straight up.
constexpr double kLiftoffS = 15.0;  // The motor's ignition.
constexpr double kLiftoffMassKg = 2.285;
constexpr double kPropellantKg = 0.180;
// The H68's thrust every 0.1 s from ignition, from the same model.
constexpr double kThrustStepS = 0.1;
constexpr double kThrustN[] = {5.6,  31.2, 52.2, 60.1, 59.3, 63.7, 71.8, 79.2, 85.2, 90.0, 93.6, 98.3, 99.7, 99.7,
                               98.0, 97.4, 94.5, 90.8, 83.1, 74.1, 62.9, 54.0, 45.5, 38.8, 29.3, 17.7, 0.0};
constexpr int kThrustPoints = sizeof(kThrustN) / sizeof(kThrustN[0]);
constexpr double kBurnS = kThrustStepS * (kThrustPoints - 1);
// Drag force over the speed squared. The body's is the model's average while climbing; the parachutes' give its
// descent speeds.
constexpr double kBodyDragKgPerM = 0.00125;
constexpr double kDrogueDragKgPerM = 0.121;
constexpr double kMainDragKgPerM = 0.218;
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
	if (since_ignition_s < 0.0 || since_ignition_s >= kBurnS) return 0.0;
	const double position = since_ignition_s / kThrustStepS;
	const int index = static_cast<int>(position);
	const double fraction = position - index;
	return kThrustN[index] + (kThrustN[index + 1] - kThrustN[index]) * fraction;
}

// The propellant burns at an even rate.
double massKg(double since_ignition_s) {
	if (since_ignition_s <= 0.0) return kLiftoffMassKg;
	const double burnt = since_ignition_s >= kBurnS ? 1.0 : since_ignition_s / kBurnS;
	return kLiftoffMassKg - kPropellantKg * burnt;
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
	return (thrustN(t_s_ - kLiftoffS) + drag_n) / massKg(t_s_ - kLiftoffS) - kGravityMs2;
}
