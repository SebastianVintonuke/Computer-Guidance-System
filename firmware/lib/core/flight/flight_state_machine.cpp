#include "flight/flight_state_machine.h"

#include <math.h>

#include "flight/altitude.h"
#include "units.h"

namespace flight {
namespace {

bool hasElapsed(uint32_t now_us, uint32_t start_us, uint32_t duration_ms) {
	return now_us - start_us >= duration_ms * units::kUsPerMs;
}

void addToMean(float& mean, float value, uint32_t count) { mean += (value - mean) / count; }

}  // namespace

Rates ratesFor(State state) {
	switch (state) {
		case State::PoweredOn:
			return {constants::rates::kPoweredOnImuPeriodUs, constants::rates::kPoweredOnBaroPeriodUs,
			        constants::rates::kPoweredOnStatusPeriodUs};
		case State::Waiting:
			return {constants::rates::kWaitingImuPeriodUs, constants::rates::kWaitingBaroPeriodUs,
			        constants::rates::kWaitingStatusPeriodUs};
		default:
			return {constants::rates::kFullImuPeriodUs, constants::rates::kFullBaroPeriodUs,
			        constants::rates::kFullStatusPeriodUs};
	}
}

const char* stateName(State state) {
	switch (state) {
		case State::PoweredOn:
			return "POWERED_ON";
		case State::Armed:
			return "ARMED";
		case State::InFlight:
			return "IN_FLIGHT";
		case State::Apogee:
			return "APOGEE";
		case State::Stabilization:
			return "STABILIZATION";
		case State::Descent:
			return "DESCENT";
		case State::Waiting:
			return "WAITING";
	}
	return "";
}

const char* reasonName(Reason reason) {
	switch (reason) {
		case Reason::Boot:
			return "BOOT";
		case Reason::ArmSwitchOn:
			return "ARM_SWITCH_ON";
		case Reason::ArmSwitchOff:
			return "ARM_SWITCH_OFF";
		case Reason::LaunchAccel:
			return "LAUNCH_ACCEL";
		case Reason::LaunchBaro:
			return "LAUNCH_BARO";
		case Reason::ApogeeBaro:
			return "APOGEE_BARO";
		case Reason::ApogeeTimeout:
			return "APOGEE_TIMEOUT";
		case Reason::ApogeeActionDone:
			return "APOGEE_ACTION_DONE";
		case Reason::Landed:
			return "LANDED";
		case Reason::LandedTimeout:
			return "LANDED_TIMEOUT";
		case Reason::MainAltitude:
			return "MAIN_ALTITUDE";
		case Reason::MainTimeout:
			return "MAIN_TIMEOUT";
	}
	return "";
}

void FlightStateMachine::onImu(uint32_t t_us, const ImuSample& sample) {
	accel_g_ = sqrtf(sample.ax * sample.ax + sample.ay * sample.ay + sample.az * sample.az) /
	           constants::physics::kStandardGravityMs2;

	if (calibrating_) addCalibrationImu(t_us, sample);

	if (state_ != State::Armed) return;
	if (accel_g_ <= config_.launch_g) {
		launch_accel_high_ = false;
		return;
	}
	if (!launch_accel_high_) {
		launch_accel_high_ = true;
		launch_accel_since_us_ = t_us;
	}
	if (hasElapsed(t_us, launch_accel_since_us_, config_.launch_ms)) launch_by_accel_ = true;
}

void FlightStateMachine::onBaro(uint32_t t_us, const BaroSample& sample) {
	if (calibrating_) {
		calib_baro_count_++;
		addToMean(calib_mean_.p0_pa, sample.pressure_pa, calib_baro_count_);
	}
	if (!has_p0_) return;

	altitude_m_ = barometricAltitudeM(sample.pressure_pa, p0_pa_);
	switch (state_) {
		case State::Armed:
			if (altitude_m_ > config_.launch_alt_m) launch_by_baro_ = true;
			break;
		case State::InFlight:
			detectApogee(t_us);
			break;
		case State::Stabilization:
			detectMainAltitude(t_us);
			break;
		case State::Descent:
			detectLanding(t_us);
			break;
		default:
			break;
	}
}

Output FlightStateMachine::update(uint32_t t_us, bool arm_closed, bool self_test_ok) {
	debounceArmSwitch(t_us, arm_closed);

	Output out;
	if (!booted_) {
		booted_ = true;
		transitionTo(State::PoweredOn, Reason::Boot, out);
	} else {
		switch (state_) {
			case State::PoweredOn:
				updatePoweredOn(t_us, self_test_ok, out);
				break;
			case State::Armed:
				if (launch_by_accel_) {
					phase_start_us_ = t_us;
					transitionTo(State::InFlight, Reason::LaunchAccel, out);
				} else if (launch_by_baro_) {
					phase_start_us_ = t_us;
					transitionTo(State::InFlight, Reason::LaunchBaro, out);
				} else if (!switch_closed_) {
					has_p0_ = false;
					altitude_m_ = 0.0f;
					transitionTo(State::PoweredOn, Reason::ArmSwitchOff, out);
				}
				break;
			case State::InFlight:
				if (apogee_detected_) {
					phase_start_us_ = t_us;
					transitionTo(State::Apogee, Reason::ApogeeBaro, out);
				} else if (hasElapsed(t_us, phase_start_us_, config_.apogee_timeout_ms)) {
					phase_start_us_ = t_us;
					transitionTo(State::Apogee, Reason::ApogeeTimeout, out);
				}
				break;
			case State::Apogee:
				// The apogee action is opening the drogue, which the caller does on entry.
				transitionTo(State::Stabilization, Reason::ApogeeActionDone, out);
				break;
			case State::Stabilization:
				if (main_altitude_detected_) {
					transitionTo(State::Descent, Reason::MainAltitude, out);
				} else if (hasElapsed(t_us, phase_start_us_, config_.main_timeout_ms)) {
					transitionTo(State::Descent, Reason::MainTimeout, out);
				}
				break;
			case State::Descent:
				if (landed_detected_) {
					transitionTo(State::Waiting, Reason::Landed, out);
				} else if (hasElapsed(t_us, phase_start_us_, config_.landed_timeout_ms)) {
					transitionTo(State::Waiting, Reason::LandedTimeout, out);
				}
				break;
			case State::Waiting:
				break;
		}
	}

	out.state = state_;
	out.alt_cm = static_cast<int32_t>(lroundf(altitude_m_ * 100.0f));
	return out;
}

void FlightStateMachine::debounceArmSwitch(uint32_t t_us, bool closed) {
	if (closed == switch_closed_) {
		switch_changing_ = false;
		return;
	}
	if (!switch_changing_) {
		switch_changing_ = true;
		switch_change_us_ = t_us;
	}
	if (hasElapsed(t_us, switch_change_us_, config_.arm_debounce_ms)) {
		switch_closed_ = closed;
		switch_changing_ = false;
	}
}

void FlightStateMachine::restartCalibration(uint32_t t_us) {
	calibrating_ = true;
	calib_start_us_ = t_us;
	calib_imu_count_ = 0;
	calib_baro_count_ = 0;
	calib_mean_ = RampCalibration{};
}

void FlightStateMachine::addCalibrationImu(uint32_t t_us, const ImuSample& sample) {
	// The bias is the mean, so it can be off by up to the spread. The spread does not depend on the bias.
	const float gyro_rad_s[] = {sample.gx, sample.gy, sample.gz};
	const float max_spread_rad_s = config_.calib_gyro_spread_dps * units::kDegToRad;
	for (int axis = 0; axis < 3; axis++) {
		float& low = calib_gyro_min_rad_s_[axis];
		float& high = calib_gyro_max_rad_s_[axis];
		low = (calib_imu_count_ == 0) ? gyro_rad_s[axis] : fminf(low, gyro_rad_s[axis]);
		high = (calib_imu_count_ == 0) ? gyro_rad_s[axis] : fmaxf(high, gyro_rad_s[axis]);
		if (high - low > max_spread_rad_s) {
			// It moved: the time to stay still counts again from here, without this sample.
			restartCalibration(t_us);
			return;
		}
	}

	calib_imu_count_++;
	addToMean(calib_mean_.gx_bias_rad_s, sample.gx, calib_imu_count_);
	addToMean(calib_mean_.gy_bias_rad_s, sample.gy, calib_imu_count_);
	addToMean(calib_mean_.gz_bias_rad_s, sample.gz, calib_imu_count_);
}

void FlightStateMachine::updatePoweredOn(uint32_t t_us, bool self_test_ok, Output& out) {
	if (!switch_closed_ || !self_test_ok) {
		calibrating_ = false;
		return;
	}
	if (!calibrating_) {
		restartCalibration(t_us);
		return;
	}
	if (!hasElapsed(t_us, calib_start_us_, config_.calib_ms)) return;
	if (calib_imu_count_ == 0 || calib_baro_count_ == 0) return;

	calibrating_ = false;
	has_p0_ = true;
	p0_pa_ = calib_mean_.p0_pa;
	altitude_m_ = 0.0f;
	out.calibrated = true;
	out.calibration = calib_mean_;
	transitionTo(State::Armed, Reason::ArmSwitchOn, out);
}

void FlightStateMachine::transitionTo(State to, Reason reason, Output& out) {
	out.transition = true;
	out.from = state_;
	out.to = to;
	out.reason = reason;
	out.deploy_drogue = to == State::Apogee;
	out.deploy_main = to == State::Descent;
	state_ = to;

	launch_accel_high_ = false;
	launch_by_accel_ = false;
	launch_by_baro_ = false;
	apogee_tracking_ = false;
	apogee_below_count_ = 0;
	apogee_detected_ = false;
	main_below_count_ = 0;
	main_altitude_detected_ = false;
	landed_tracking_ = false;
	landed_detected_ = false;
}

void FlightStateMachine::detectApogee(uint32_t t_us) {
	if (!hasElapsed(t_us, phase_start_us_, config_.apogee_lockout_ms)) return;

	// The maximum starts after the lockout, so a pressure transient during propulsion cannot set it.
	if (!apogee_tracking_ || altitude_m_ > apogee_max_m_) {
		apogee_tracking_ = true;
		apogee_max_m_ = altitude_m_;
		apogee_below_count_ = 0;
		return;
	}
	if (apogee_max_m_ - altitude_m_ < config_.apogee_drop_m) {
		apogee_below_count_ = 0;
		return;
	}
	apogee_below_count_++;
	if (apogee_below_count_ >= config_.apogee_samples) apogee_detected_ = true;
}

void FlightStateMachine::detectMainAltitude(uint32_t t_us) {
	// After a low apogee the altitude is already below the limit, and the parachutes must still open apart.
	if (!hasElapsed(t_us, phase_start_us_, config_.main_delay_ms)) return;

	if (altitude_m_ >= config_.main_alt_m) {
		main_below_count_ = 0;
		return;
	}
	main_below_count_++;
	if (main_below_count_ >= config_.main_samples) main_altitude_detected_ = true;
}

void FlightStateMachine::detectLanding(uint32_t t_us) {
	const float low = (landed_tracking_ && altitude_m_ > landed_min_m_) ? landed_min_m_ : altitude_m_;
	const float high = (landed_tracking_ && altitude_m_ < landed_max_m_) ? landed_max_m_ : altitude_m_;
	if (!landed_tracking_ || high - low >= config_.landed_alt_m) {
		landed_tracking_ = true;
		landed_window_start_us_ = t_us;
		landed_min_m_ = altitude_m_;
		landed_max_m_ = altitude_m_;
		return;
	}
	landed_min_m_ = low;
	landed_max_m_ = high;

	const bool at_one_g = fabsf(accel_g_ - 1.0f) <= config_.landed_accel_tolerance_g;
	if (at_one_g && hasElapsed(t_us, landed_window_start_us_, config_.landed_window_ms))
		landed_detected_ = true;
}

}  // namespace flight
