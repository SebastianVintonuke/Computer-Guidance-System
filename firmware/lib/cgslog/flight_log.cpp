#include "flight_log.h"

#include <math.h>

#include <initializer_list>

#include "json_writer.h"
#include "units.h"

namespace cgslog {
namespace {

constexpr uint8_t kImuStream = 1;
constexpr uint8_t kBaroStream = 2;
constexpr uint8_t kStateStream = 3;
constexpr uint8_t kStatusStream = 4;
constexpr uint8_t kCalibStream = 5;

// Payloads as declared in the "fields" of each stream. Both supported chips are little-endian.
struct __attribute__((packed)) ImuPayload {
		uint32_t t;
		int16_t ax, ay, az, gx, gy, gz;
};
static_assert(sizeof(ImuPayload) == 16, "imu0 fields");

struct __attribute__((packed)) BaroPayload {
		uint32_t t;
		uint32_t p_raw, t_raw;
};
static_assert(sizeof(BaroPayload) == 12, "baro0 fields");

struct __attribute__((packed)) StatePayload {
		uint32_t t;
		uint8_t from, to, reason;
};
static_assert(sizeof(StatePayload) == 7, "state fields");

struct __attribute__((packed)) StatusPayload {
		uint32_t t;
		int32_t alt_cm;
		uint8_t flags;
};
static_assert(sizeof(StatusPayload) == 9, "status fields");

struct __attribute__((packed)) CalibPayload {
		uint32_t t;
		int16_t gx_bias, gy_bias, gz_bias;
		uint32_t p0_pa;
};
static_assert(sizeof(CalibPayload) == 14, "calib fields");

// The rate streams declare is their highest one, as section 4 of the spec defines it.
int32_t fullRateHz(uint32_t period_us) { return static_cast<int32_t>(units::kUsPerS / period_us); }

void integerMember(JsonWriter& json, const char* name, int32_t value) {
	json.key(name);
	json.integer(value);
}

void booleanMember(JsonWriter& json, const char* name, bool value) {
	json.key(name);
	json.boolean(value);
}

void numberMember(JsonWriter& json, const char* name, float value) {
	json.key(name);
	json.number(value);
}

void stringMember(JsonWriter& json, const char* name, const char* value) {
	json.key(name);
	json.string(value);
}

void streamStart(JsonWriter& json, int id, const char* name, const char* fields) {
	json.beginObject();
	integerMember(json, "id", id);
	stringMember(json, "name", name);
	stringMember(json, "fields", fields);
}

void writeImuStream(JsonWriter& json, const LogSetup& setup) {
	const uint8_t accel_field = static_cast<uint8_t>(setup.imu_config.accel_range);
	const uint8_t gyro_field = static_cast<uint8_t>(setup.imu_config.gyro_range);

	streamStart(json, kImuStream, "imu0", "t:u32,ax:i16,ay:i16,az:i16,gx:i16,gy:i16,gz:i16");
	stringMember(json, "model", "MPU6050");
	integerMember(json, "rate_hz", fullRateHz(flight::ratesFor(flight::State::Armed).imu_period_us));
	json.key("config");
	json.beginObject();
	integerMember(json, "addr", setup.imu_address);
	integerMember(json, "accel_fs_g", constants::sensors::kMpu6050AccelFsG[accel_field]);
	integerMember(json, "gyro_fs_dps", constants::sensors::kMpu6050GyroFsDps[gyro_field]);
	integerMember(json, "dlpf_cfg", setup.imu_config.dlpf_cfg);
	json.endObject();
	stringMember(json, "mount", setup.imu_mount);
	json.endObject();
}

void writeBaroStream(JsonWriter& json, const LogSetup& setup) {
	const int filter_field = static_cast<int>(setup.baro_config.filter);
	const bmp280::Calibration& calib = setup.baro_calibration;

	streamStart(json, kBaroStream, "baro0", "t:u32,p_raw:u32,t_raw:u32");
	stringMember(json, "model", "BMP280");
	integerMember(json, "rate_hz", fullRateHz(flight::ratesFor(flight::State::Armed).baro_period_us));
	json.key("config");
	json.beginObject();
	integerMember(json, "addr", setup.baro_address);
	integerMember(json, "osrs_p", 1 << (static_cast<int>(setup.baro_config.pressure_oversampling) - 1));
	integerMember(json, "osrs_t", 1 << (static_cast<int>(setup.baro_config.temperature_oversampling) - 1));
	integerMember(json, "filter", filter_field == 0 ? 0 : 1 << filter_field);
	json.endObject();

	json.key("calib");
	json.beginObject();
	json.key("T");
	json.beginArray();
	for (int32_t value : {int32_t{calib.t1}, int32_t{calib.t2}, int32_t{calib.t3}}) json.integer(value);
	json.endArray();
	json.key("P");
	json.beginArray();
	for (int32_t value :
	     {int32_t{calib.p1}, int32_t{calib.p2}, int32_t{calib.p3}, int32_t{calib.p4}, int32_t{calib.p5},
	      int32_t{calib.p6}, int32_t{calib.p7}, int32_t{calib.p8}, int32_t{calib.p9}}) {
		json.integer(value);
	}
	json.endArray();
	json.endObject();
	json.endObject();
}

void writeStateStream(JsonWriter& json) {
	streamStart(json, kStateStream, "state", "t:u32,from:u8,to:u8,reason:u8");
	json.key("enums");
	json.beginObject();
	stringMember(json, "from", "state");
	stringMember(json, "to", "state");
	stringMember(json, "reason", "reason");
	json.endObject();
	json.endObject();
}

void writeStatusStream(JsonWriter& json) {
	streamStart(json, kStatusStream, "status", "t:u32,alt_cm:i32,flags:u8");
	integerMember(json, "rate_hz", fullRateHz(flight::ratesFor(flight::State::Armed).status_period_us));
	json.key("bits");
	json.beginObject();
	json.key("flags");
	json.beginArray();
	for (const char* bit : {"arm_switch", "imu_ok", "baro_ok", "log_ok"}) json.string(bit);
	json.endArray();
	json.endObject();
	json.endObject();
}

void writeCalibStream(JsonWriter& json) {
	streamStart(json, kCalibStream, "calib", "t:u32,gx_bias:i16,gy_bias:i16,gz_bias:i16,p0_pa:u32");
	json.endObject();
}

void writeEnums(JsonWriter& json) {
	json.key("enums");
	json.beginObject();
	json.key("state");
	json.beginArray();
	for (int i = 0; i < flight::kStateCount; i++)
		json.string(flight::stateName(static_cast<flight::State>(i)));
	json.endArray();
	json.key("reason");
	json.beginArray();
	for (int i = 0; i < flight::kReasonCount; i++)
		json.string(flight::reasonName(static_cast<flight::Reason>(i)));
	json.endArray();
	json.endObject();
}

void writeFlightConfig(JsonWriter& json, const flight::Config& config) {
	json.key("flight_config");
	json.beginObject();
	booleanMember(json, "use_baro", config.use_baro);
	numberMember(json, "launch_g", config.launch_g);
	integerMember(json, "launch_ms", static_cast<int32_t>(config.launch_ms));
	numberMember(json, "launch_alt_m", config.launch_alt_m);
	integerMember(json, "apogee_lockout_ms", static_cast<int32_t>(config.apogee_lockout_ms));
	numberMember(json, "confirm_alt_m", config.confirm_alt_m);
	integerMember(json, "prepare_after_launch_ms", static_cast<int32_t>(config.prepare_after_launch_ms));
	numberMember(json, "apogee_drop_m", config.apogee_drop_m);
	integerMember(json, "apogee_samples", static_cast<int32_t>(config.apogee_samples));
	integerMember(json, "apogee_timeout_ms", static_cast<int32_t>(config.apogee_timeout_ms));
	numberMember(json, "main_alt_m", config.main_alt_m);
	integerMember(json, "main_delay_ms", static_cast<int32_t>(config.main_delay_ms));
	integerMember(json, "main_samples", static_cast<int32_t>(config.main_samples));
	integerMember(json, "main_timeout_ms", static_cast<int32_t>(config.main_timeout_ms));
	numberMember(json, "landed_alt_m", config.landed_alt_m);
	integerMember(json, "landed_window_ms", static_cast<int32_t>(config.landed_window_ms));
	numberMember(json, "landed_accel_tolerance_g", config.landed_accel_tolerance_g);
	numberMember(json, "landed_gyro_dps", config.landed_gyro_dps);
	integerMember(json, "landed_timeout_ms", static_cast<int32_t>(config.landed_timeout_ms));
	integerMember(json, "arm_debounce_ms", static_cast<int32_t>(config.arm_debounce_ms));
	integerMember(json, "calib_ms", static_cast<int32_t>(config.calib_ms));
	numberMember(json, "calib_gyro_spread_dps", config.calib_gyro_spread_dps);
	integerMember(json, "pad_level_ms", static_cast<int32_t>(config.pad_level_ms));
	numberMember(json, "pad_rest_tolerance_g", config.pad_rest_tolerance_g);
	integerMember(json, "pad_rest_ms", static_cast<int32_t>(config.pad_rest_ms));
	json.endObject();
}

void writeHeaderJson(JsonWriter& json, const LogSetup& setup, uint32_t session) {
	json.beginObject();

	json.key("fw");
	json.beginObject();
	stringMember(json, "name", setup.fw_name);
	stringMember(json, "ver", setup.fw_version);
	stringMember(json, "git", setup.fw_git);
	stringMember(json, "target", setup.fw_target);
	json.endObject();

	json.key("session");
	json.beginObject();
	integerMember(json, "boot", static_cast<int32_t>(session));
	json.endObject();

	json.key("time");
	json.beginObject();
	stringMember(json, "field", "t");
	stringMember(json, "unit", "us");
	stringMember(json, "source", "micros");
	integerMember(json, "bits", 32);
	json.endObject();

	json.key("streams");
	json.beginArray();
	writeImuStream(json, setup);
	if (setup.has_baro) writeBaroStream(json, setup);
	writeStateStream(json);
	writeStatusStream(json);
	writeCalibStream(json);
	json.endArray();

	writeEnums(json);
	writeFlightConfig(json, setup.flight_config);
	json.endObject();
}

}  // namespace

bool FlightLog::begin(const LogSetup& setup) {
	if (!writer_.open()) return false;

	JsonWriter json(header_json_, sizeof(header_json_));
	writeHeaderJson(json, setup, writer_.sessionNumber());
	if (!json.ok()) return false;

	return writer_.writeHeader(header_json_, json.size()) && writer_.sync();
}

bool FlightLog::logImu(uint32_t t_us, const ImuRaw& raw) {
	const ImuPayload payload = {t_us, raw.ax, raw.ay, raw.az, raw.gx, raw.gy, raw.gz};
	return writer_.writeRecord(kImuStream, &payload, sizeof(payload));
}

bool FlightLog::logBaro(uint32_t t_us, const BaroRaw& raw) {
	const BaroPayload payload = {t_us, raw.pressure, raw.temperature};
	return writer_.writeRecord(kBaroStream, &payload, sizeof(payload));
}

bool FlightLog::logState(uint32_t t_us, flight::State from, flight::State to, flight::Reason reason) {
	const StatePayload payload = {t_us, static_cast<uint8_t>(from), static_cast<uint8_t>(to),
	                              static_cast<uint8_t>(reason)};
	return writer_.writeRecord(kStateStream, &payload, sizeof(payload));
}

bool FlightLog::logStatus(uint32_t t_us, int32_t alt_cm, const StatusFlags& flags) {
	const uint8_t bits = static_cast<uint8_t>((flags.arm_switch ? 0x01 : 0) | (flags.imu_ok ? 0x02 : 0) |
	                                          (flags.baro_ok ? 0x04 : 0) | (flags.log_ok ? 0x08 : 0));
	const StatusPayload payload = {t_us, alt_cm, bits};
	return writer_.writeRecord(kStatusStream, &payload, sizeof(payload));
}

bool FlightLog::logCalib(uint32_t t_us, const mpu6050::GyroBias& bias, float p0_pa) {
	const CalibPayload payload = {t_us, bias.gx, bias.gy, bias.gz, static_cast<uint32_t>(lroundf(p0_pa))};
	return writer_.writeRecord(kCalibStream, &payload, sizeof(payload));
}

}  // namespace cgslog
