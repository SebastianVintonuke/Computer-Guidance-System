#pragma once

#include "bmp280_driver.h"
#include "flight/flight_state_machine.h"
#include "flight_log.h"
#include "arm_input_port.h"
#include "indicator_port.h"
#include "log_sink_port.h"
#include "main_controller_port.h"
#include "mpu6050_driver.h"
#include "parachute_output_port.h"

/// IMainController implementation for the Pi Pico 2: owns the drivers, schedules their work and
/// connects them to the flight state machine and the log.
class Pico2MainController : public IMainController {
	public:
		/// Creates the controller without touching the hardware. Call begin() to start it.
		///
		/// @param log_sink Where the log goes. Must outlive this object.
		/// @param arm_input Says whether the rocket is armed. Must outlive this object.
		/// @param drogue Opens the parachute that stabilizes the rocket. Must outlive this object.
		/// @param main_parachute Opens the parachute for the descent. Must outlive this object.
		/// @param indicator Tells the people around how the rocket is. Must outlive this object.
		/// @param flight_config Thresholds and times of the state machine. With use_baro false, the barometer is
		///                      not started, read nor logged.
		Pico2MainController(ILogSink& log_sink, IArmInput& arm_input, IParachuteOutput& drogue,
		                    IParachuteOutput& main_parachute, IIndicator& indicator,
		                    const flight::Config& flight_config = {});

		/// Starts the indicator with a short beep, and then the I2C bus, the sensors, the arm switch, the
		/// parachute outputs and the log.
		///
		/// Anything that fails to start fails the self-test, so the system cannot arm.
		void begin() override;

		/// Reads the sensors that are due, runs the state machine and writes to the log.
		void update() override;

	private:
		/// Reads the IMU, logs the sample and feeds the state machine.
		///
		/// @param now_us Current time.
		void readImu(uint32_t now_us);

		/// Reads the barometer, logs the measurement and feeds the state machine.
		///
		/// @param now_us Current time.
		void readBaro(uint32_t now_us);

		/// Applies the deployment, the calibration and the transition decided by the state machine, and logs
		/// them.
		///
		/// @param now_us Current time.
		/// @param out Output of the state machine.
		void applyDecisions(uint32_t now_us, const flight::Output& out);

		Mpu6050Driver imu_;
		Bmp280Driver baro_;
		IArmInput& arm_input_;
		IParachuteOutput& drogue_;
		IParachuteOutput& main_parachute_;
		IIndicator& indicator_;
		cgslog::FlightLog log_;
		flight::FlightStateMachine flight_;
		flight::State state_ = flight::State::PoweredOn;
		mpu6050::GyroBias gyro_bias_;

		bool imu_started_ = false;
		bool baro_started_ = false;
		bool log_started_ = false;
		bool parachutes_started_ = false;
		bool imu_read_ok_ = false;
		bool baro_read_ok_ = false;

		uint32_t last_imu_us_ = 0;
		uint32_t last_baro_us_ = 0;
		uint32_t last_status_us_ = 0;
		uint32_t last_sync_us_ = 0;
};
