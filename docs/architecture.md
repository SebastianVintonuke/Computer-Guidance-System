# Architecture

Goal: the flight logic **must not depend on the hardware**. The same code has to run on the Pi Pico 2, on another
board such as an ESP32, in the PC tests and, later, in a simulator that replays flights from a log.

## Firmware layers

```mermaid
flowchart LR
    subgraph HW["Hardware (real targets only)"]
        MPU[MPU6500 / MPU6050]
        BMP[BMP280]
        SD[microSD]
        CON[USB console]
        SW[Arm plug / buzzer / LED]
        BANK[Capacitor bank / nichrome]
    end

    subgraph DRV["drivers/ — I/O, depends on Arduino"]
        DMPU[mpu6050]
        DBMP[bmp280]
        DSD["sd_log_sink (in targets/pico2)"]
        DCON[serial_log_sink]
        DARM[gpio_plug_arm_input]
        DBANK["capacitor_bank + bank_parachute_output"]
    end

    subgraph PORTS["ports/ — interfaces"]
        IMainController
        IImu
        IBarometer
        ILogSink
        IArmInput
        IParachuteOutput
        IIndicator
    end

    subgraph CORE["core/ — pure, no Arduino"]
        MODEL["sensors/: raw → SI models"]
        FSM["flight/: state machine, barometric and inertial altitude"]
        FIRE["firing/: the bank's firing sequence"]
    end

    LOG["cgslog/ — format writer"]
    TGT["targets/pico2 — main.cpp"]

    MPU --- DMPU
    BMP --- DBMP
    SD --- DSD
    CON --- DCON
    SW --- DARM
    BANK --- DBANK
    DMPU -. implements .-> IImu
    DBMP -. implements .-> IBarometer
    DSD -. implements .-> ILogSink
    DCON -. implements .-> ILogSink
    DARM -. implements .-> IArmInput
    DBANK -. implements .-> IParachuteOutput
    DBANK --> FIRE
    TGT -. implements .-> IMainController
    TGT --> PORTS
    TGT --> CORE
    TGT --> LOG
    LOG --> ILogSink
    MODEL --> FSM
```

| Folder | What it holds | May depend on |
|---|---|---|
| `firmware/lib/core/` | **Sensor models** (raw → SI, pure), **flight logic** (state machine, barometric and inertial altitude, detectors) and the bank's **firing sequence** | nothing: only `<stdint.h>` and `<math.h>` |
| `firmware/lib/ports/` | Interfaces: `IMainController`, `IImu`, `IBarometer`, `ILogSink`, `IArmInput`, `IParachuteOutput`, `IIndicator` | `core` (sample types) |
| `firmware/lib/cgslog/` | Writer of the [log format](../log-format/SPEC.md): header, records, CRC. `FlightLog` declares the stage 1 streams | `ports` (`ILogSink`), `core` (types and configuration) |
| `firmware/lib/drivers/` | Real adapters: they talk I2C/SPI and deliver raw data, read the arm plug, charge the bank and light the nichrome | `ports`, `core`, Arduino, Wire, SdFat |
| `firmware/targets/<board>/` | Composition root: its implementation of `IMainController` creates the drivers, wires them up and runs the loop | everything |
| `shared/` | Shared [constants](../shared/constants.jsonc), from which the C++ and TypeScript copies are generated | nothing |
| `firmware/test/` | Native tests of `core` and `cgslog`, with fakes of the ports | `core`, `cgslog`, `ports` |

**Golden rule:** `core`, `ports` and `cgslog` never include `Arduino.h`. That is why they build in PlatformIO's
`native` env and are tested on the PC. If one of them stops building in `native`, a hardware dependency got in.

## Driver vs. sensor model

Each sensor is split in two:

- **Driver** (`drivers/`): I/O only. It configures the chip, reads the registers and delivers **raw counts**. It also
  exposes what the log header needs to declare: address, configuration and factory calibration.
- **Model** (`core/sensors/`): pure functions that decode the register bytes and convert raw → SI, from the
  configuration and the calibration.

The state machine only receives SI units and does not know which sensor model is there. This split makes replaying
flights possible: in a replay, the raw data comes from the log instead of the driver, and the conversion and the logic
are exactly the same as in flight.

## The loop on the Pico 2 (pseudocode)

```
setup:
  logSink.begin(): opens CGSnnnnn.BIN
  write the header: each driver's descriptor + the core's streams + flight_config

loop (scheduled by micros()):
  t = clock.micros()
  if IMU is due:   raw = imu.read();  log(imu0, t, raw);  fsm.onImu(t, mpu6050::toSi(raw, cfg, bias))
  if baro is due:  raw = baro.read(); log(baro0, t, raw); fsm.onBaro(t, bmp280::toSi(raw, calib))
  out = fsm.update(t, armInput.closed(), selfTestOk)
  if out.calibrated: bias = mpu6050::gyroBiasFromSi(...); log(calib, ...)
  if out.transition: log(state, ...); sync(); if back to POWERED_ON: bias = 0
  if out.prepare_outputs: drogue.prepare(); main.prepare()   // charges the bank
  if out.deploy_drogue: drogue.deploy()
  if out.deploy_main:   main.deploy()
  if WAITING reached:   drogue.finish(); main.finish()      // stops charging
  drogue.update(); main.update()                              // advances the firing sequence
  if status is due:  log(status, t, out.alt_cm, flags)
  indicator.show(out.state)
```

The flight logic does no I/O: it receives data and returns decisions. The target is what reads, logs and acts.

## Conventions

- **SI units** inside the core: m, s, m/s², rad/s and Pa. Time comes in as `uint32_t` in µs; the core never calls
  `millis()` or `micros()`.
- **Only `float`, never `double`.** The RP2350's Cortex-M33 has a single-precision FPU, so `float` is the fast one.
  Using it everywhere also makes the board's results comparable with a replay on the PC.
- **No dynamic memory** (`new`/`malloc`), **no exceptions** and no RTTI in the core. Fixed-size buffers. It is not for
  lack of RAM: it is so that the flight cannot fail by running out of memory halfway.
- **Interfaces with virtual methods:** their cost is negligible on this board.
- **Reference frames:** raw data is stored in the sensor's frame. The mounting orientation (`mount`, defined in the
  target) is applied when converting. The body frame has z along the rocket's axis, toward the nose, so that on the rail
  it matches the world's vertical ([ADR 0007](adr/0007-body-z-axis-toward-the-nose.md)).
- **Language:** everything in English: documentation, identifiers, code comments, commit messages and the viewer's
  interface.
- **Commit messages:** `type(scope): summary`, with the summary in the imperative and no final period, for example
  `feat(firmware): add flight core and ports`.
  - **Types:** `feat`, `fix`, `docs`, `test`, `refactor`, `build` and `chore`.
  - **Scopes:** `firmware`, `tools`, `viewer`, `log-format` and `hardware`. Left out if the change affects the whole
    repo.

## How to add a sensor

1. A driver in `firmware/lib/drivers/<model>_driver`: I/O only, delivers raw data and exposes its configuration and its
   calibration.
2. A pure model in `firmware/lib/core/sensors/<model>_model`: raw → SI, with native tests.
3. `log-format/sensors/<model>.md`: fields, configuration, conversion and test vectors.
4. A TypeScript converter in `tools/`, validated with the same vectors.
5. Declare it in `firmware/lib/cgslog/flight_log` as a new stream, with a free `id`, and wire it up in the target.

[SPEC.md](../log-format/SPEC.md) and the generic decoder **do not change**.

## How to add a constant

Following [ADR 0008](adr/0008-single-source-for-constants.md):

1. If it changes with the flight configuration, or the firmware and the decoder share it, it goes in
   [constants.jsonc](../shared/constants.jsonc). Building the firmware regenerates its copies.
2. If a single file uses it, it goes in that file, with a name. If several files of one system share it, in a `.h`: for
   example, the pins in `targets/<board>/board_pins.h`.
3. If it comes from a datasheet, it goes with its sensor's driver, unless the decoder needs it too.
4. The documentation mentions it by name. The tests keep their own values.

## How to add a board

1. Create `firmware/targets/<board>/` with its `main.cpp`, its pins and its implementation of `IMainController`.
2. Add the matching env in `platformio.ini`.
3. Reuse the drivers if the board uses the Arduino core (the ESP32 has it). If not, write new drivers for the same
   ports.

`core`, `cgslog` and the log format do not change.

## How to add a storage

1. Implement `ILogSink` in `firmware/lib/drivers/`, or in the target if it depends on that board's libraries, like
   `SdLogSink` in `targets/pico2/`.
2. Plug it into the target's `main.cpp`.

The controller, `cgslog`, `core` and the log format do not change. Today there are `SerialLogSink`, for the bench, and
`SdLogSink`, for the microSD card ([ADR 0006](adr/0006-microsd-for-the-log-not-internal-flash.md)).

## What this design leaves open (future stages)

- **Replay simulator:** one more target (`targets/replay`, env `native`) whose "drivers" read a `.BIN`. It feeds the
  same models and the same state machine, and lets what the rocket decided be compared with what the current code
  decides, or with other parameters. It is different from [`targets/sim`](../firmware/README.md#simulating-a-flight),
  which already exists and makes up a flight instead of replaying a real one.
- **Two cores:** already used for the log on the SD card
  ([ADR 0010](adr/0010-the-sd-card-is-written-from-the-second-core.md)). To add other work to core 1, the same rule
  holds: each peripheral belongs to a single core, and whatever crosses from one to the other goes through a queue that
  does not block.
- **2D/3D web viewer:** consumes the decoder in `tools/`. The flight math the decisions are made with stays in C++, and
  the viewer only draws. Since the log does not carry the attitude yet, [viewer/](../viewer/) computes it by integrating
  the gyroscope, only to show it. Once the firmware has an estimator (stage 4), it should record it and the viewer should
  use that one. Without GPS, the 3D view shows attitude and altitude, but not the horizontal drift.
- **Telemetry:** the same record framing (sync + id + payload + CRC) works for a radio link.
