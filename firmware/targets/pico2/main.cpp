#include <Arduino.h>

#include "bank_parachute_output.h"
#include "board_pins.h"
#include "capacitor_bank.h"
#include "gpio_indicator.h"
#include "gpio_plug_arm_input.h"
#include "pico2_main_controller.h"
#include "queued_log_sink.h"
#include "sd_log_sink.h"
#include "serial_log_sink.h"

static constexpr uint32_t kConsoleBaud = 115200;
// Long enough to start make monitor by hand after the board starts.
static constexpr uint32_t kConsoleTimeoutMs = 30000;
// The bank reaches GP26 through 18 kΩ over 10 kΩ.
static constexpr float kBankDivider = 28.0f / 10.0f;
// About 13 s of log at the full rate, to ride out a slow card. Must be a power of two.
static constexpr size_t kLogQueueSize = 32768;

// Where the log goes. To store it somewhere else, plug another ILogSink in here. The pico2-sd env picks
// the microSD card, and pico2 the console for the bench. With the card, core 0 only queues the bytes and
// core 1 writes them, so that waiting for the card never delays the sensors or the flight decisions.
#ifdef CGS_LOG_TO_SD
static SdLogSink card(SPI, kSdCsPin, kSdSckPin, kSdMosiPin, kSdMisoPin);
static uint8_t log_queue_buffer[kLogQueueSize];
static ByteQueue log_queue(log_queue_buffer);
static QueuedLogSink log_sink(card, log_queue);
#else
static SerialLogSink log_sink(Serial, kConsoleTimeoutMs);
#endif
// Whether the flight decisions use the barometer. The pico2-sd-imu env flies with the IMU alone: see
// "Without a barometer" in docs/state-machine.md.
#ifdef CGS_IMU_ONLY
static constexpr bool kUseBaro = false;
#else
static constexpr bool kUseBaro = true;
#endif

#ifdef CGS_BENCH_REHEARSAL
// Bench rehearsal, never to fly: a pull by hand is the launch and counts as a confirmed flight, the bank charges
// shortly before the first igniter, and the igniters fire by time. See "Bench rehearsal" in
// docs/state-machine.md.
static constexpr float kRehearsalConfirmAltM = -1000.0f;
static constexpr uint32_t kRehearsalFlightMs = 20000;
static constexpr uint32_t kRehearsalChargeLeadMs = 2000;
static constexpr uint32_t kRehearsalBetweenIgnitersMs = 2000;
#endif

/// @return The state machine's default settings, with or without the barometer.
static flight::Config makeFlightConfig() {
	flight::Config config;
	config.use_baro = kUseBaro;
#ifdef CGS_BENCH_REHEARSAL
	config.confirm_alt_m = kRehearsalConfirmAltM;
	config.prepare_after_launch_ms = kRehearsalFlightMs - kRehearsalChargeLeadMs;
	// The apogee timeout comes first: the IMU's apogee needs samples after the lockout.
	config.apogee_lockout_ms = kRehearsalFlightMs;
	config.apogee_timeout_ms = kRehearsalFlightMs;
	config.main_delay_ms = kRehearsalBetweenIgnitersMs;
#endif
	return config;
}

// What arms the rocket: pulling a shorted plug out of a jack. For a switch that arms when closed, use
// GpioArmInput instead.
static GpioPlugArmInput arm_input(kArmSwitchPin);
// What opens each parachute: the igniters on the Argentum board's capacitor bank, which also light the phase LEDs.
// The bank only charges once the flight is confirmed. Before connecting a charge, see "Before connecting a
// parachute" in docs/state-machine.md. With a LED on a bare pin instead, use GpioParachuteOutput.
static CapacitorBank bank(kBankChargePin, kBankVoltagePin, kBankDivider, kDrogueGatePin, kMainGatePin);
static BankParachuteOutput drogue(bank, 0);
static BankParachuteOutput main_parachute(bank, 1);
static GpioIndicator indicator(kBuzzerPin, kLedPin);
static Pico2MainController controller(log_sink, arm_input, drogue, main_parachute, indicator, makeFlightConfig());

void setup() {
	// The bank's charge switch off from the very start, instead of floating until the controller starts the bank.
	digitalWrite(kBankChargePin, LOW);
	pinMode(kBankChargePin, OUTPUT);
	Serial.begin(kConsoleBaud);
	controller.begin();
}

void loop() { controller.update(); }

#ifdef CGS_LOG_TO_SD
// Core 1. The card belongs to it once begin() has opened the file on core 0.
void loop1() { log_sink.pump(); }
#endif
