#include "pico2_main_controller.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"
#include "flight/indicator_pattern.h"

// Set from the git checkout by build_src_flags in platformio.ini.
#ifndef CGS_FW_GIT
#define CGS_FW_GIT "unknown"
#endif

// The simulation sets its own, so that its logs cannot pass for a real flight.
#ifndef CGS_FW_TARGET
#define CGS_FW_TARGET "pico2"
#endif

namespace {

constexpr const char* kFwName = "cgs";
constexpr const char* kFwVersion = "0.1.0";
constexpr const char* kImuMount = "+X+Y+Z";
constexpr uint32_t kSyncPeriodUs = 1000000;
constexpr uint32_t kBootBeepMs = 200;

constexpr uint32_t kI2cClockHz = 400000;

// A period of 0 means the task is off.
bool isDue(uint32_t now_us, uint32_t last_us, uint32_t period_us) {
	return period_us != 0 && now_us - last_us >= period_us;
}

}  // namespace

Pico2MainController::Pico2MainController(ILogSink& log_sink, IArmInput& arm_input, IParachuteOutput& drogue,
                                         IParachuteOutput& main_parachute, IIndicator& indicator,
                                         const flight::Config& flight_config)
	: imu_(Wire),
	  baro_(Wire),
	  arm_input_(arm_input),
	  drogue_(drogue),
	  main_parachute_(main_parachute),
	  indicator_(indicator),
	  log_(log_sink),
	  flight_(flight_config) {}

void Pico2MainController::begin() {
	// First of all, so that the outputs are inactive for as little time as possible without an owner.
	const bool drogue_started = drogue_.begin();
	const bool main_started = main_parachute_.begin();
	parachutes_started_ = drogue_started && main_started;

	// Before anything that can block, so that it shows the board started even if something else fails.
	indicator_.begin();
	indicator_.set(true);
	delay(kBootBeepMs);
	indicator_.set(false);

	Wire.begin();
	Wire.setClock(kI2cClockHz);
	imu_started_ = imu_.begin();
	const bool use_baro = flight_.config().use_baro;
	baro_started_ = use_baro && baro_.begin();
	arm_input_.begin();

	cgslog::LogSetup setup = {};
	setup.fw_name = kFwName;
	setup.fw_version = kFwVersion;
	setup.fw_git = CGS_FW_GIT;
	setup.fw_target = CGS_FW_TARGET;
	setup.imu_address = imu_.address();
	setup.imu_config = imu_.config();
	setup.imu_mount = kImuMount;
	setup.has_baro = use_baro;
	setup.baro_address = baro_.address();
	setup.baro_config = baro_.config();
	setup.baro_calibration = baro_.calibration();
	setup.flight_config = flight_.config();
	log_started_ = log_.begin(setup);
}

void Pico2MainController::update() {
	const uint32_t now_us = micros();
	const flight::Rates rates = flight::ratesFor(state_);

	if (isDue(now_us, last_imu_us_, rates.imu_period_us)) {
		last_imu_us_ = now_us;
		readImu(now_us);
	}
	const bool use_baro = flight_.config().use_baro;
	if (use_baro && isDue(now_us, last_baro_us_, rates.baro_period_us)) {
		last_baro_us_ = now_us;
		readBaro(now_us);
	}

	const bool arm_closed = arm_input_.closed();
	const bool self_test_ok = imu_started_ && (baro_started_ || !use_baro) && log_started_ && parachutes_started_;
	const flight::Output out = flight_.update(now_us, arm_closed, self_test_ok);
	state_ = out.state;
	applyDecisions(now_us, out);
	drogue_.update(now_us);
	main_parachute_.update(now_us);
	indicator_.set(flight::indicatorOn(out.state, self_test_ok, now_us));

	if (isDue(now_us, last_status_us_, rates.status_period_us)) {
		last_status_us_ = now_us;
		log_.logStatus(now_us, out.alt_cm,
		               cgslog::StatusFlags{arm_closed, imu_read_ok_, baro_read_ok_, log_.healthy()});
	}
	if (isDue(now_us, last_sync_us_, kSyncPeriodUs)) {
		last_sync_us_ = now_us;
		log_.sync();
	}
}

void Pico2MainController::readImu(uint32_t now_us) {
	ImuRaw raw;
	imu_read_ok_ = imu_started_ && imu_.read(raw);
	if (!imu_read_ok_) return;

	log_.logImu(now_us, raw);
	flight_.onImu(now_us, mpu6050::toSi(raw, imu_.config(), gyro_bias_));
}

void Pico2MainController::readBaro(uint32_t now_us) {
	BaroRaw raw;
	baro_read_ok_ = baro_started_ && baro_.read(raw);
	if (!baro_read_ok_) return;

	log_.logBaro(now_us, raw);
	flight_.onBaro(now_us, bmp280::toSi(raw, baro_.calibration()));
}

void Pico2MainController::applyDecisions(uint32_t now_us, const flight::Output& out) {
	// Before logging, because writing to the log can block.
	if (out.flight_confirmed) {
		drogue_.prepare(now_us);
		main_parachute_.prepare(now_us);
	}
	if (out.deploy_drogue) drogue_.deploy(now_us);
	if (out.deploy_main) main_parachute_.deploy(now_us);
	if (out.transition && out.to == flight::State::Waiting) {
		drogue_.finish(now_us);
		main_parachute_.finish(now_us);
	}

	if (out.calibrated) {
		const flight::RampCalibration& calibration = out.calibration;
		gyro_bias_ = mpu6050::gyroBiasFromSi(calibration.gx_bias_rad_s, calibration.gy_bias_rad_s,
		                                     calibration.gz_bias_rad_s, imu_.config());
		log_.logCalib(now_us, gyro_bias_, calibration.p0_pa);
	}
	if (out.transition) {
		// The next calibration must measure the whole offset again.
		if (out.to == flight::State::PoweredOn) gyro_bias_ = mpu6050::GyroBias{};
		log_.logState(now_us, out.from, out.to, out.reason);
		log_.sync();
		last_sync_us_ = now_us;
	}
}
