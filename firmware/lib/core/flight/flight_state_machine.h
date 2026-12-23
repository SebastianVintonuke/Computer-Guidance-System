#pragma once

#include "flight/inertial.h"
#include "generated_constants.h"
#include "sensors/types.h"

/// Pure flight logic: takes SI samples, time and inputs, and returns decisions. It does no I/O.
///
/// Spec: docs/state-machine.md
namespace flight {

/// Flight states. Enum values are the ones in the log's "state" enum.
enum class State : uint8_t {
	PoweredOn = 0,
	Armed = 1,
	InFlight = 2,
	Apogee = 3,
	Stabilization = 4,
	Descent = 5,
	Waiting = 6
};

/// Why a transition happened. Enum values are the ones in the log's "reason" enum.
enum class Reason : uint8_t {
	Boot = 0,
	ArmSwitchOn = 1,
	ArmSwitchOff = 2,
	LaunchAccel = 3,
	LaunchBaro = 4,
	ApogeeBaro = 5,
	ApogeeTimeout = 6,
	ApogeeActionDone = 7,
	Landed = 8,
	LandedTimeout = 9,
	MainAltitude = 10,
	MainTimeout = 11,
	ApogeeImu = 12,
	MainDelay = 13,
	LaunchNotConfirmed = 14
};

/// How many values each enum has. They must follow the last value: a test checks it.
constexpr int kStateCount = static_cast<int>(State::Waiting) + 1;
constexpr int kReasonCount = static_cast<int>(Reason::LaunchNotConfirmed) + 1;

/// Thresholds and times. Field names are the ones in the log's "flight_config".
struct Config {
		/// false to fly with the IMU alone: see "Without a barometer" in docs/state-machine.md.
		bool use_baro = true;
		uint32_t arm_debounce_ms = constants::flight::kArmDebounceMs;
		uint32_t calib_ms = constants::flight::kCalibMs;
		float calib_gyro_spread_dps = constants::flight::kCalibGyroSpreadDps;
		uint32_t pad_level_ms = constants::flight::kPadLevelMs;
		float pad_rest_tolerance_g = constants::flight::kPadRestToleranceG;
		uint32_t pad_rest_ms = constants::flight::kPadRestMs;
		float launch_g = constants::flight::kLaunchG;
		uint32_t launch_ms = constants::flight::kLaunchMs;
		float launch_alt_m = constants::flight::kLaunchAltM;
		uint32_t apogee_lockout_ms = constants::flight::kApogeeLockoutMs;
		float confirm_alt_m = constants::flight::kConfirmAltM;
		uint32_t prepare_after_launch_ms = constants::flight::kPrepareAfterLaunchMs;
		float apogee_drop_m = constants::flight::kApogeeDropM;
		uint32_t apogee_samples = constants::flight::kApogeeSamples;
		uint32_t apogee_timeout_ms = constants::flight::kApogeeTimeoutMs;
		float main_alt_m = constants::flight::kMainAltM;
		uint32_t main_delay_ms = constants::flight::kMainDelayMs;
		uint32_t main_samples = constants::flight::kMainSamples;
		uint32_t main_timeout_ms = constants::flight::kMainTimeoutMs;
		float landed_alt_m = constants::flight::kLandedAltM;
		uint32_t landed_window_ms = constants::flight::kLandedWindowMs;
		float landed_accel_tolerance_g = constants::flight::kLandedAccelToleranceG;
		float landed_gyro_dps = constants::flight::kLandedGyroDps;
		uint32_t landed_timeout_ms = constants::flight::kLandedTimeoutMs;
};

/// Result of the calibration on the launch rail.
struct RampCalibration {
		float gx_bias_rad_s = 0.0f, gy_bias_rad_s = 0.0f, gz_bias_rad_s = 0.0f;
		float p0_pa = 0.0f;
};

/// What the state machine decided in one update().
struct Output {
		State state = State::PoweredOn;
		int32_t alt_cm = 0;

		/// True if a transition happened: from, to and reason are only meaningful in that case.
		bool transition = false;
		State from = State::PoweredOn;
		State to = State::PoweredOn;
		Reason reason = Reason::Boot;

		/// True once per flight, when the outputs that fire must get ready: the flight is confirmed and
		/// prepare_after_launch_ms passed since the launch.
		bool prepare_outputs = false;
		/// True once per flight, when the parachute that stabilizes the rocket must open: at the apogee.
		bool deploy_drogue = false;
		/// True once per flight, when the parachute for the descent must open.
		bool deploy_main = false;

		/// True if the calibration just finished: calibration is only meaningful in that case.
		bool calibrated = false;
		RampCalibration calibration;
};

/// Time between samples of each stream. 0 means the stream is off.
struct Rates {
		uint32_t imu_period_us;
		uint32_t baro_period_us;
		uint32_t status_period_us;
};

/// Looks up how often to read the sensors and report the status in a state.
///
/// @param state State to look up.
/// @return The periods for that state.
Rates ratesFor(State state);

/// Looks up the label of a state.
///
/// @param state State to look up.
/// @return The label in the log's "state" enum.
const char* stateName(State state);

/// Looks up the label of a reason.
///
/// @param reason Reason to look up.
/// @return The label in the log's "reason" enum.
const char* reasonName(Reason reason);

/// The flight state machine. Time is in µs and may wrap around, but must not go backwards.
class FlightStateMachine {
	public:
		/// @param config Thresholds and times to use.
		explicit FlightStateMachine(const Config& config = {}) : config_(config) {}

		/// Feeds an IMU sample.
		///
		/// @param t_us Time of the sample.
		/// @param sample Acceleration and angular velocity in SI units.
		void onImu(uint32_t t_us, const ImuSample& sample);

		/// Feeds a barometer sample.
		///
		/// @param t_us Time of the sample.
		/// @param sample Pressure and temperature in SI units.
		void onBaro(uint32_t t_us, const BaroSample& sample);

		/// Evaluates the transitions. Makes at most one per call, so each one can be logged.
		///
		/// Timeouts run here, so it keeps working if a sensor stops delivering samples. The first
		/// call reports the boot as a transition from PoweredOn to PoweredOn.
		///
		/// @param t_us Current time.
		/// @param arm_closed Raw state of the arm switch: true if closed. It is debounced here.
		/// @param self_test_ok true if the self-test passed. Arming is not possible otherwise.
		/// @return The current state and what was decided in this call.
		Output update(uint32_t t_us, bool arm_closed, bool self_test_ok);

		/// @return The thresholds and times in use.
		const Config& config() const { return config_; }

	private:
		/// Debounces the arm switch.
		///
		/// @param t_us Current time.
		/// @param closed Raw state of the switch: true if closed.
		void debounceArmSwitch(uint32_t t_us, bool closed);

		/// Starts the calibration over, with no samples.
		///
		/// @param t_us Time the new calibration starts.
		void restartCalibration(uint32_t t_us);

		/// Adds an IMU sample to the calibration, or starts it over if the rocket moved.
		///
		/// @param t_us Time of the sample.
		/// @param sample Angular velocity to average.
		void addCalibrationImu(uint32_t t_us, const ImuSample& sample);

		/// Advances the calibration, arming if it finishes.
		///
		/// @param t_us Current time.
		/// @param self_test_ok true if the self-test passed.
		/// @param out Receives the calibration and the transition, if any.
		void updatePoweredOn(uint32_t t_us, bool self_test_ok, Output& out);

		/// Moves to another state and clears the detectors.
		///
		/// @param to State to move to.
		/// @param reason Why the transition happens.
		/// @param out Receives the transition.
		void transitionTo(State to, Reason reason, Output& out);

		/// Checks that the launch became a flight: that the rocket climbed confirm_alt_m before apogee_lockout_ms
		/// ended. Otherwise it goes back to ARMED, so that a knock on the pad never fires anything.
		///
		/// @param t_us Current time.
		/// @param out Receives the transition back to ARMED, if any.
		/// @return true if the flight is confirmed, or there is still time to confirm it.
		bool confirmFlight(uint32_t t_us, Output& out);

		/// Follows gravity on the pad, and integrates the vertical velocity from the first sample away from rest.
		///
		/// @param t_us Time of the sample.
		/// @param sample Acceleration and angular velocity in SI units.
		void trackInertial(uint32_t t_us, const ImuSample& sample);

		/// Without a barometer: detects the apogee when the vertical velocity stops being positive.
		///
		/// @param t_us Time of the sample.
		void detectApogeeImu(uint32_t t_us);

		/// Without a barometer: detects the landing when the rocket lies still at 1 g.
		///
		/// @param t_us Time of the sample.
		/// @param sample Acceleration and angular velocity in SI units.
		void detectLandingImu(uint32_t t_us, const ImuSample& sample);

		/// Tracks the altitude since launch to detect the apogee.
		///
		/// @param t_us Time of the sample.
		void detectApogee(uint32_t t_us);

		/// Tracks the altitude to detect when the main parachute must open.
		///
		/// @param t_us Time of the sample.
		void detectMainAltitude(uint32_t t_us);

		/// Tracks the altitude and the acceleration to detect the landing.
		///
		/// @param t_us Time of the sample.
		void detectLanding(uint32_t t_us);

		Config config_;
		State state_ = State::PoweredOn;
		bool booted_ = false;
		uint32_t phase_start_us_ = 0;  // Launch while in flight, apogee after it.

		bool switch_closed_ = false;
		bool switch_changing_ = false;
		uint32_t switch_change_us_ = 0;

		bool calibrating_ = false;
		uint32_t calib_start_us_ = 0;
		uint32_t calib_imu_count_ = 0;
		uint32_t calib_baro_count_ = 0;
		RampCalibration calib_mean_;
		float calib_gyro_min_rad_s_[3] = {};
		float calib_gyro_max_rad_s_[3] = {};

		bool has_p0_ = false;
		float p0_pa_ = 0.0f;
		float altitude_m_ = 0.0f;
		float accel_g_ = 0.0f;

		bool launch_accel_high_ = false;
		uint32_t launch_accel_since_us_ = 0;
		bool launch_by_accel_ = false;
		bool launch_by_baro_ = false;
		bool flight_confirmed_ = false;
		bool outputs_prepared_ = false;

		bool apogee_tracking_ = false;
		float apogee_max_m_ = 0.0f;
		uint32_t apogee_below_count_ = 0;
		bool apogee_detected_ = false;

		uint32_t main_below_count_ = 0;
		bool main_altitude_detected_ = false;

		bool has_last_imu_ = false;
		uint32_t last_imu_us_ = 0;
		bool pad_leveled_ = false;
		bool integrating_ = false;
		bool resting_ = false;
		uint32_t rest_since_us_ = 0;
		float pad_ax_ = 0.0f, pad_ay_ = 0.0f, pad_az_ = 0.0f;
		VerticalInertial inertial_;

		bool landed_tracking_ = false;
		uint32_t landed_window_start_us_ = 0;
		float landed_min_m_ = 0.0f;
		float landed_max_m_ = 0.0f;
		bool landed_detected_ = false;
};

}  // namespace flight
