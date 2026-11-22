#include <Arduino.h>

#include "board_pins.h"
#include "gpio_indicator.h"
#include "gpio_plug_arm_input.h"
#include "gpio_parachute_output.h"
#include "pico2_main_controller.h"
#include "queued_log_sink.h"
#include "sd_log_sink.h"
#include "serial_log_sink.h"

static constexpr uint32_t kConsoleBaud = 115200;
// Long enough to start make monitor by hand after the board starts.
static constexpr uint32_t kConsoleTimeoutMs = 30000;
static constexpr uint32_t kParachuteLedPulseMs = 1000;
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
// Whether the flight decisions use the barometer. The pico2-sd-imu env flies with the IMU alone: see "Sin barometro" in
// docs/state-machine.md.
#ifdef CGS_IMU_ONLY
static constexpr bool kUseBaro = false;
#else
static constexpr bool kUseBaro = true;
#endif

/// @return The state machine's default settings, with or without the barometer.
static flight::Config makeFlightConfig() {
	flight::Config config;
	config.use_baro = kUseBaro;
	return config;
}

// What arms the rocket: pulling a shorted plug out of a jack. For a switch that arms when closed, use
// GpioArmInput instead.
static GpioPlugArmInput arm_input(kArmSwitchPin);
// What opens each parachute. For now, two LEDs on the bench stand in for the charges. Before connecting
// anything that fires, see "Antes de conectar un paracaídas" in docs/state-machine.md.
static GpioParachuteOutput drogue(kDrogueLedPin, kParachuteLedPulseMs);
static GpioParachuteOutput main_parachute(kMainLedPin, kParachuteLedPulseMs);
static GpioIndicator indicator(kBuzzerPin, kLedPin);
static Pico2MainController controller(log_sink, arm_input, drogue, main_parachute, indicator, makeFlightConfig());

void setup() {
	// Nothing charges the capacitor bank yet, so its switch is held off from the start instead of left floating.
	pinMode(kBankChargePin, OUTPUT);
	digitalWrite(kBankChargePin, LOW);
	Serial.begin(kConsoleBaud);
	controller.begin();
}

void loop() { controller.update(); }

#ifdef CGS_LOG_TO_SD
// Core 1. The card belongs to it once begin() has opened the file on core 0.
void loop1() { log_sink.pump(); }
#endif
