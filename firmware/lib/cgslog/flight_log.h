#pragma once

#include "flight/flight_state_machine.h"
#include "log_writer.h"
#include "sensors/bmp280_model.h"
#include "sensors/mpu6050_model.h"

namespace cgslog {

/// Everything the log header declares about this run.
struct LogSetup {
		const char* fw_name;
		const char* fw_version;
		const char* fw_git;
		const char* fw_target;

		uint8_t imu_address;
		mpu6050::Config imu_config;
		/// Mounting orientation of the IMU, as in section 4.2 of the spec.
		const char* imu_mount;

		/// false to leave the barometer stream out of the header. The other baro_ fields are then ignored.
		bool has_baro = true;
		uint8_t baro_address;
		bmp280::Config baro_config;
		bmp280::Calibration baro_calibration;

		flight::Config flight_config;
};

/// Bits of the "flags" field in the status stream.
struct StatusFlags {
		bool arm_switch;
		bool imu_ok;
		bool baro_ok;
		bool log_ok;
};

/// The stage 1 flight log: declares its five streams and writes their records.
///
/// Spec: section 9 of log-format/SPEC.md
class FlightLog {
	public:
		/// @param sink Where the log goes. Must outlive this object.
		explicit FlightLog(ILogSink& sink) : writer_(sink) {}

		/// Opens a new log and writes its header.
		///
		/// Must succeed before logging records: they are rejected otherwise.
		///
		/// @param setup What the header declares.
		/// @return true if the log is ready, false if the sink failed or the header does not fit.
		bool begin(const LogSetup& setup);

		/// Writes a record of the imu0 stream.
		///
		/// @param t_us Time of the sample.
		/// @param raw Sample in raw counts.
		/// @return true if the record was accepted, false otherwise.
		bool logImu(uint32_t t_us, const ImuRaw& raw);

		/// Writes a record of the baro0 stream.
		///
		/// @param t_us Time of the measurement.
		/// @param raw Measurement in raw counts.
		/// @return true if the record was accepted, false otherwise.
		bool logBaro(uint32_t t_us, const BaroRaw& raw);

		/// Writes a record of the state stream.
		///
		/// @param t_us Time of the transition.
		/// @param from State it left.
		/// @param to State it entered.
		/// @param reason Why it happened.
		/// @return true if the record was accepted, false otherwise.
		bool logState(uint32_t t_us, flight::State from, flight::State to, flight::Reason reason);

		/// Writes a record of the status stream.
		///
		/// @param t_us Current time.
		/// @param alt_cm Altitude computed on board, in cm.
		/// @param flags Health of the system.
		/// @return true if the record was accepted, false otherwise.
		bool logStatus(uint32_t t_us, int32_t alt_cm, const StatusFlags& flags);

		/// Writes a record of the calib stream.
		///
		/// @param t_us Time the calibration finished.
		/// @param bias Gyro offset in raw counts.
		/// @param p0_pa Reference pressure in Pa. It is rounded to a whole number.
		/// @return true if the record was accepted, false otherwise.
		bool logCalib(uint32_t t_us, const mpu6050::GyroBias& bias, float p0_pa);

		/// Makes everything logged so far survive a power cut.
		///
		/// @return true if the sink succeeded, false otherwise.
		bool sync() { return writer_.sync(); }

		/// @return true if the log is open and nothing has failed since the last accepted write.
		bool healthy() const { return writer_.healthy(); }

	private:
		static constexpr size_t kHeaderBufferSize = 2048;

		LogWriter writer_;
		char header_json_[kHeaderBufferSize];
};

}  // namespace cgslog
