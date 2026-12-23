# firmware

Flight firmware in C++. It is a single PlatformIO project with one env per board. See
[architecture.md](../docs/architecture.md) for the layers and their rules.

## Structure

```
firmware/
├── lib/
│   ├── core/      # PURE: sensor models (raw → SI), state machine, barometric and inertial altitude, firing sequence
│   ├── ports/     # interfaces: IMainController, IImu, IBarometer, ILogSink, IArmInput, IParachuteOutput, IIndicator
│   ├── cgslog/    # writer of the log format (../log-format/SPEC.md)
│   ├── logqueue/  # PURE: byte queue between cores and QueuedLogSink, which writes the SD card from core 1
│   └── drivers/   # real adapters: mpu6050, bmp280, arm switch or plug, capacitor bank and its nichromes, buzzer and LED, console log — they depend on Arduino
├── targets/
│   ├── pico2/     # main.cpp and Pico2MainController: create the drivers, wire them to the core and run the loop.
│   │              # Also SdLogSink, which uses arduino-pico's SdFat and SPI
│   └── sim/       # simulated flight on the PC: fake Arduino, I2C bus and sensors, and a model of the flight
└── test/          # native tests (Unity) of core and cgslog, with the same structure as lib/
```

`targets/` is not called `boards/` because PlatformIO reserves `boards/` for custom board manifests.

## Envs

| Env | Platform | What for |
|---|---|---|
| `pico2` | fork `maxgerhardt/platform-raspberrypi`, board `rpipico2`, core `arduino-pico` | Pi Pico 2 (RP2350), with the log over the console; default env |
| `pico2-sd` | same as `pico2` | the same board, with the log on the microSD card: `make flash BOARD=pico2-sd` |
| `pico2-sd-imu` | same as `pico2` | like `pico2-sd`, but flies with the IMU alone, without a barometer ([without a barometer](../docs/state-machine.md#without-a-barometer)): `make flash BOARD=pico2-sd-imu` |
| `pico2-flight` | same as `pico2` | **the flight version**: `pico2-sd-imu` under its own name in the log: `make flash BOARD=pico2-flight` |
| `pico2-sd-rehearsal` | same as `pico2` | **bench rehearsal, never to fly**: a pull by hand is the launch, the bank charges at 18 s, nichrome 1 lights at 20 s and nichrome 2, 2 s later ([rehearsal](../docs/state-machine.md#bench-rehearsal)): `make flash BOARD=pico2-sd-rehearsal` |
| `native` | `native` | tests of the pure code on the PC, without hardware: `make test` |
| `sim` | `native` | simulated flight on the PC, with the real controller and drivers: `make sim` |
| `sim-imu` | `native` | the same simulated flight, with the IMU alone: `pio run -d firmware -e sim-imu` and then `firmware/.pio/build/sim-imu/program \| cgs decode -` |

`pico2-flight` and `pico2-sd-rehearsal` were called `pico2-vuelo` and `pico2-sd-ensayo` until 2026-12, and logs from
before then carry those names in their header.

The commands run from the repo root. Why this tool:
[ADR 0004](../docs/adr/0004-build-and-flash-with-platformio-cli-and-make.md).

```bash
make build                # builds for the default board (pico2)
make flash                # builds and flashes
make monitor              # shows the board's log, decoded
make dev                  # flashes and shows the log
make sim                  # simulates a flight on the PC and shows its log
make size                 # RAM and flash use
make test                 # tests of the firmware, the decoder and the viewer, without hardware
make flash BOARD=<env>    # the same for another board
```

## Tests

Each file in `lib/` has its counterpart in `test/`, at the same path and with its own class:

| Code | Test | Class |
|---|---|---|
| `lib/core/sensors/bmp280_model.cpp` | `test/core/sensors/test_bmp280_model/test_bmp280_model.cpp` | `TestBmp280Model` |

- PlatformIO only recognizes a folder with the `test_` prefix as a suite, and builds each suite as a separate program.
  That is why each test file goes in its own folder and has its own `main`.
- `test/cgslog/test_fixtures` regenerates the files in `log-format/fixtures/` on every `make test`.
- The tests are `static` methods of the class, because Unity's `RUN_TEST` takes function pointers. `run()` runs them
  all.

## Viewing the log

With `SerialLogSink`, the USB port carries only the log's bytes, and `make monitor` shows them as text with the
[decoder](../tools/README.md). The firmware prints nothing else: everything that matters is in the log.

The board waits up to 30 s for the port to be opened, so as not to lose the header. If it is not opened in time, the log
stays closed and it cannot be armed: the board has to be restarted with `make monitor` running. At the full rate it is
about 135 lines per second, so to look at something specific it is best to
[filter with a pipe](../tools/README.md#watching-a-board-live).

With `make flash BOARD=pico2-sd`, the log goes to the microSD card. Each boot creates the first free name from
`CGS00001.BIN`, and if it cannot open the card, the self-test fails and it cannot be armed. To read it, disconnect USB,
take the card out and decode the file on the PC with `cgs decode`.

## Simulating a flight

`make sim` runs a whole flight on the PC, in under a second, and shows its log with the decoder:

```bash
make sim | grep -E ' (state|calib) '                         # only the events
make sim SEED=7                                              # different sensor noise
firmware/.pio/build/sim/program > flight.BIN                 # saves the log, to decode it later
firmware/.pio/build/sim/program | cgs decode - --out flight/ # one CSV per stream
```

It runs the same `Pico2MainController`, the same drivers, the same state machine and the same `cgslog` as the board.
The only fake part is what lies beneath the drivers: the Arduino API, the I2C bus and the sensors' registers. Time is
virtual, so the result is always the same for the same seed. The log says `"target":"sim"` in its header, so it is not
mistaken for a real flight.

| Time | What happens |
|---|---|
| 0 s | Powered on, with the arm plug in |
| 5 s | The plug is pulled out: it arms |
| 15 s | The motor ignites: the H68, with its thrust curve, for 2.6 s |
| about 22.8 s | Apogee, at about 210 m |
| about 23.5 s | The firmware detects the apogee and orders the stabilization parachute to open. It falls at about 13 m/s |
| about 28.3 s | At about 150 m, it orders the main to open. It falls at about 7.8 m/s |
| about 47 s | It lands and lies on its side. The simulation ends 20 s later |

The rocket is the final one, from the team's OpenRocket model (Modelo LASC v1): H68 motor, 2.285 kg at liftoff, 180 g
of propellant and the drag coefficients of the body and of each parachute. In OpenRocket it reaches 211 m at 7.85 s,
and here 209.6 m at 7.78 s.

The parachutes open only if the firmware orders it, through `IParachuteOutput`: without the order, the rocket falls
without slowing down. At the end, on stderr, comes what really happened in the model, to compare it with what the
firmware detected. A test in `make test` makes that comparison ([sim.test.ts](../tools/test/sim.test.ts)).

**What it does not prove:** the flight is vertical, and the motor's vibration is made up. It does not model the
barometer's filter or pressure spikes, nor the real timing of the bus or of writing the log, and it does not replace the
tests on the board with the real sensors.

## Rules

- `core`, `ports` and `cgslog` **do not include `Arduino.h`** and have to build in `native`.
- No `new`/`malloc` or exceptions in the core. Only `float`, never `double`.
- **Constants:** named, and the shared ones in [constants.jsonc](../shared/constants.jsonc)
  ([ADR 0008](../docs/adr/0008-single-source-for-constants.md)). `lib/core/generated_constants.h` is generated on every
  build.
- Time is injected (`uint32_t` in µs). The core does not call `millis()`/`micros()`.
- **Log:** `main.cpp` picks the implementation of `ILogSink`
  ([ADR 0006](../docs/adr/0006-microsd-for-the-log-not-internal-flash.md)). The `pico2` env uses `SerialLogSink`, for
  the bench, and `pico2-sd` uses `SdLogSink`, with the SdFat library `arduino-pico` already includes, behind a
  `QueuedLogSink` to write from core 1 ([ADR 0010](../docs/adr/0010-the-sd-card-is-written-from-the-second-core.md)).
- **Sensors:** the MPU6050 and BMP280 drivers are our own and minimal, because the raw data and the calibration are
  needed, and generic libraries usually hide them.
