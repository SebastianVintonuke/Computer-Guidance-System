# Roadmap

## Stage 1 — Log format and initial system on the Pico 2

Hardware: the team's Argentum board, with a Raspberry Pi Pico 2 (RP2350), an MPU6500 IMU, a BMP280, a microSD card and the
capacitor bank that lights the nichromes. See [hardware/](../hardware/README.md).

| Step | What | Done when | Status |
|---|---|---|---|
| 1.1 | Repo structure, documentation and build infrastructure | `make dev` flashes a hello world on the Pico 2 and it shows on the serial console | Done |
| 1.2 | `native` env in `platformio.ini`, sensor models and state machine in `core` | `pio test -e native` passes with the vectors in [sensors/](../log-format/sensors/) and the sequences of each transition; `make build` builds | Done |
| 1.3 | `cgslog`: writer of the header and the records, plus CRC | A native test generates the fixtures in [log-format/fixtures/](../log-format/fixtures/) (`minimal`, `truncated`, `corrupt`) with their `.expected.json` | Done |
| 1.4 | Minimal TypeScript decoder in `tools/`: `.BIN` → CSV per stream (raw + SI) | Decodes the three fixtures exactly as their `.expected.json` | Done |
| 1.5 | Drivers (MPU6050, BMP280, SD) and loop in `targets/pico2` | Writes to the SD card; loop duration and memory use measured and noted | Done |
| 1.6 | Bench tests (see below) | Bench logs decoded and reviewed; `flight_config` thresholds tuned | Partly done |
| 1.7 | First flight | The flight log decodes completely and the transitions make sense | Done on 2026-11-22 |

**Progress:**

- **Firmware and log:** all the drivers are there, with the log on the microSD card written from the second core
  ([ADR 0010](adr/0010-the-sd-card-is-written-from-the-second-core.md)). In a 30-minute test, the loop took at most
  0.54 ms.
- **Arming and firing:** it arms with a "remove before flight" plug, and the parachutes open with nichromes lit from the
  capacitor bank.
- **Flight with the IMU alone:** the firmware can fly without the barometer, with the apogee from the inertial velocity
  ([without a barometer](state-machine.md#without-a-barometer)). That is how it flew, because the BMP280 module held the
  I2C bus at 0.
- **Beyond the plan:** there are also the [flight simulation](../firmware/README.md#simulating-a-flight) and a first
  [viewer](../viewer/README.md), which belongs to stage 3.

**First flight (1.7):** the log decoded completely and the transitions make sense. The firmware detected the launch and
the apogee, and gave both firing orders. But no parachute opened, and the log showed problems in the firmware and the
wiring. See the [report and the pending list](flights/README.md#2026-11-22-first-flight).

### Before the next flight

1. **Do not arm with a failing IMU:** the calibration has to require samples during the whole `calib_ms`, and the
   self-test has to fail if the IMU stops answering.
2. **Secure the IMU wiring,** which dropped out four times on the rail.
3. **Record the bank voltage, the VSYS voltage and the firing pulses in the log,** to know whether each nichrome got
   current.
4. **Check channel 2** (GP21, the main's).
5. **Fix the `micros()` wraparound in `cgs decode`,** for logs longer than 71 min.

### Bench tests (1.6)

| Test | What for | Status |
|---|---|---|
| Still for 10 minutes | IMU noise and bias drift, noise of the barometric altitude | Partly done: the gyroscope's noise at rest reached 0.73 °/s |
| Shakes and knocks | No false launches, and a strong, sustained pull does trigger | Done: a 7 g pull by hand climbed about 2 m, far from [confirming a flight](state-machine.md#flight-confirmation) |
| Stairs or elevator | Real barometric altitude against measured; "apogee" when starting to go down | No record |
| Power cut in the middle of a log | The file stays readable up to the last `sync()` | No record |
| SD card latency | Look for gaps in `t` with different cards | Done with one card: it stalled for up to 128 ms, with no gaps in the IMU |
| Nichrome firing | The bank charges and lights each nichrome | Done, with the [bench rehearsal](state-machine.md#bench-rehearsal) |

## Future stages

- **2 — Replay simulator:** a `replay` target (`native` env) that reads a `.BIN` and runs it through the current core. It
  is useful to compare the on-board decisions with recomputed ones and to try out parameters and algorithms.
- **3 — 2D/3D web viewer:** TypeScript, Svelte and Three.js, on top of the decoder in `tools/`. Started in
  [viewer/](../viewer/): it opens a log, rebuilds it in 3D and plays it back. The 2D charts are missing.
- **4 — Better estimation and more hardware:** higher rates and estimators (Kalman for altitude and velocity, attitude
  filter), already feasible on the Pico 2. ESP32 as a new target if WiFi or Bluetooth is needed.
- **5 — Telemetry, GPS, cameras and in-flight control.** In-flight control requires closed-loop simulation (physics +
  core).
