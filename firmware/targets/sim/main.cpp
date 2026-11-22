// Runs a simulated flight on the PC through the real controller, drivers, state machine and log.
// Only what is below the drivers is fake: the Arduino API, the I2C bus and the sensors.
//
// Usage: program [SEED] | cgs decode
// The log goes to stdout, and what really happened in the flight goes to stderr to compare.

#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>
#include <stdlib.h>

#include <random>

#include "board_pins.h"
#include "fake_bmp280.h"
#include "fake_mpu6050.h"
#include "flight_model.h"
#include "gpio_indicator.h"
#include "gpio_plug_arm_input.h"
#include "pico2_main_controller.h"
#include "queued_log_sink.h"
#include "sim_parachute_output.h"
#include "stdout_log_sink.h"

static constexpr uint8_t kImuAddress = 0x68;
static constexpr uint8_t kBaroAddress = 0x76;
static constexpr uint32_t kLoopPeriodUs = 1000;
static constexpr double kLaunchDetectedAfterS = 1.0;
// As on the board: the plug is in at boot and pulled out to arm.
static constexpr double kPlugPulledS = 5.0;
static constexpr double kAfterLandingS = 20.0;
static constexpr double kMaxDurationS = 600.0;
static constexpr unsigned long kDefaultSeed = 1;
// As on the board, so that the same overflow would show here. Must be a power of two.
static constexpr size_t kLogQueueSize = 32768;

// The sim-imu env flies with the IMU alone, as the pico2-sd-imu env does on the board.
#ifdef CGS_IMU_ONLY
static constexpr bool kUseBaro = false;
#else
static constexpr bool kUseBaro = true;
#endif

int main(int argc, char** argv) {
	char* seed_end = nullptr;
	const unsigned long seed = argc > 1 ? strtoul(argv[1], &seed_end, 10) : kDefaultSeed;
	if (argc > 2 || (argc == 2 && (seed_end == argv[1] || *seed_end != '\0'))) {
		fprintf(stderr, "Usage: %s [SEED] | cgs decode\n", argv[0]);
		return 2;
	}

	FlightModel rocket;
	std::mt19937 random(seed);
	FakeMpu6050 imu(rocket, random);
	FakeBmp280 baro(rocket, random);
	Wire.attach(kImuAddress, imu);
	Wire.attach(kBaroAddress, baro);

	// The same queue as the board's SD log. The other core's pump runs here after each loop.
	StdoutLogSink stdout_sink;
	static uint8_t log_queue_buffer[kLogQueueSize];
	ByteQueue log_queue(log_queue_buffer);
	QueuedLogSink log_sink(stdout_sink, log_queue);
	SimParachuteOutput drogue(rocket, &FlightModel::deployDrogue);
	SimParachuteOutput main_parachute(rocket, &FlightModel::deployMain);
	GpioIndicator indicator(kBuzzerPin, kLedPin);
	GpioPlugArmInput arm_input(kArmSwitchPin);
	flight::Config flight_config;
	flight_config.use_baro = kUseBaro;
	Pico2MainController controller(log_sink, arm_input, drogue, main_parachute, indicator, flight_config);
	controller.begin();

	// The boot beep makes these counts more than 0 once they are taken.
	uint32_t beeps_before_flight = 0;
	uint32_t beeps_at_landing = 0;

	double now_s = micros() / 1e6;
	while (now_s < kMaxDurationS && (rocket.landingS() < 0.0 || now_s < rocket.landingS() + kAfterLandingS)) {
		rocket.advanceTo(now_s);
		if (beeps_before_flight == 0 && now_s >= rocket.liftoffS() + kLaunchDetectedAfterS) {
			beeps_before_flight = sim::risingEdges(kBuzzerPin);
		}
		if (beeps_at_landing == 0 && rocket.landingS() >= 0.0)
			beeps_at_landing = sim::risingEdges(kBuzzerPin);
		sim::setArmPinGrounded(now_s < kPlugPulledS);
		controller.update();
		log_sink.pump();
		sim::advanceTime(kLoopPeriodUs);
		now_s = micros() / 1e6;
	}
	log_sink.sync();
	log_sink.pump();
	if (log_sink.droppedBytes() > 0) fprintf(stderr, "log: dropped %u bytes\n", log_sink.droppedBytes());

	fprintf(stderr, "truth: liftoff=%.3f s apogee=%.3f s at %.1f m landing=%.3f s at %.1f m/s",
	        rocket.liftoffS(), rocket.apogeeS(), rocket.apogeeM(), rocket.landingS(),
	        rocket.landingSpeedMs());
	fprintf(stderr, " drogue=%.3f s main=%.3f s at %.1f m\n", rocket.drogueS(), rocket.mainS(),
	        rocket.mainAltitudeM());
	fprintf(stderr, "beeps: before_flight=%u in_flight=%u after_landing=%u\n", beeps_before_flight,
	        beeps_at_landing - beeps_before_flight, sim::risingEdges(kBuzzerPin) - beeps_at_landing);
	return 0;
}
