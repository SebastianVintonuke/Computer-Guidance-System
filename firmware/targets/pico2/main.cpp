#include <Arduino.h>

#include "board_pins.h"
#include "gpio_indicator.h"
#include "gpio_parachute_output.h"
#include "pico2_main_controller.h"
#include "sd_log_sink.h"
#include "serial_log_sink.h"

static constexpr uint32_t kConsoleBaud = 115200;
// Long enough to start make monitor by hand after the board starts.
static constexpr uint32_t kConsoleTimeoutMs = 30000;
static constexpr uint32_t kParachuteLedPulseMs = 1000;

// Where the log goes. To store it somewhere else, plug another ILogSink in here. The pico2-sd env picks
// the microSD card, and pico2 the console for the bench.
#ifdef CGS_LOG_TO_SD
static SdLogSink log_sink(SPI, kSdCsPin, kSdSckPin, kSdMosiPin, kSdMisoPin);
#else
static SerialLogSink log_sink(Serial, kConsoleTimeoutMs);
#endif
// What opens each parachute. For now, two LEDs on the bench stand in for the charges. Before connecting
// anything that fires, see "Antes de conectar un paracaídas" in docs/state-machine.md.
static GpioParachuteOutput drogue(kDrogueLedPin, kParachuteLedPulseMs);
static GpioParachuteOutput main_parachute(kMainLedPin, kParachuteLedPulseMs);
static GpioIndicator indicator(kBuzzerPin, kLedPin);
static Pico2MainController controller(log_sink, drogue, main_parachute, indicator);

void setup() {
	Serial.begin(kConsoleBaud);
	controller.begin();
}

void loop() { controller.update(); }
