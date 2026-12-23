# Flight state machine

It lives in `firmware/lib/core/` and is pure code: it receives samples in SI units, the time and the state of the arm
input, and returns the state and the transitions. It knows nothing about sensors, pins or where the log is stored.

## States

| State (in code and log) | Value | What happens |
|---|---|---|
| `POWERED_ON` | 0 | Self-test of the sensors and the log. Waits to be armed. |
| `ARMED` | 1 | On the rail, calibrated and ready. Logs at the full rate. |
| `IN_FLIGHT` | 2 | Launch detected: powered and coasting. |
| `APOGEE` | 3 | Highest point. The order to open the stabilization parachute (*drogue*) is given. |
| `STABILIZATION` | 4 | Falls fast under the *drogue*, down to the altitude to open the main. |
| `DESCENT` | 5 | The order to open the main parachute is given. Falls slowly until it touches the ground. |
| `WAITING` | 6 | On the ground, waiting for recovery. Sound beacon. |

```mermaid
stateDiagram-v2
    [*] --> POWERED_ON
    POWERED_ON --> ARMED: switch closed + self-test OK + calibration on the rail
    ARMED --> POWERED_ON: switch open
    ARMED --> IN_FLIGHT: launch (acceleration or altitude)
    IN_FLIGHT --> APOGEE: altitude dropping or timeout
    APOGEE --> STABILIZATION: apogee action done
    STABILIZATION --> DESCENT: altitude to open the main or timeout
    DESCENT --> WAITING: landing detected or timeout
```

## Transitions

Each transition is recorded in the `state` stream with a `reason` (the log's `reason` enum).

| From → To | Guard | `reason` |
|---|---|---|
| — → POWERED_ON | boot | `BOOT` |
| POWERED_ON → ARMED | switch closed for `arm_debounce_ms` **and** self-test OK **and** calibration on the rail complete (see below) | `ARM_SWITCH_ON` |
| ARMED → POWERED_ON | switch open for `arm_debounce_ms` | `ARM_SWITCH_OFF` |
| ARMED → IN_FLIGHT | \|a\| > `launch_g` sustained for `launch_ms` | `LAUNCH_ACCEL` |
| ARMED → IN_FLIGHT | backup: altitude > `launch_alt_m` | `LAUNCH_BARO` |
| IN_FLIGHT → ARMED | `apogee_lockout_ms` passed since launch without [confirming the flight](#flight-confirmation) | `LAUNCH_NOT_CONFIRMED` |
| IN_FLIGHT → APOGEE | flight confirmed **and** `apogee_lockout_ms` passed since launch **and** the altitude is `apogee_drop_m` below the maximum for `apogee_samples` samples in a row | `APOGEE_BARO` |
| IN_FLIGHT → APOGEE | backup: `apogee_timeout_ms` passed since launch | `APOGEE_TIMEOUT` |
| APOGEE → STABILIZATION | the order to open the *drogue* was given | `APOGEE_ACTION_DONE` |
| STABILIZATION → DESCENT | `main_delay_ms` passed since apogee **and** the altitude is below `main_alt_m` for `main_samples` samples in a row | `MAIN_ALTITUDE` |
| STABILIZATION → DESCENT | backup: `main_timeout_ms` passed since apogee | `MAIN_TIMEOUT` |
| IN_FLIGHT → APOGEE | only [without a barometer](#without-a-barometer): `apogee_lockout_ms` passed **and** the inertial vertical velocity is not positive for `apogee_samples` IMU samples in a row | `APOGEE_IMU` |
| STABILIZATION → DESCENT | only without a barometer: `main_delay_ms` passed since apogee | `MAIN_DELAY` |
| DESCENT → WAITING | the altitude varies less than `landed_alt_m` for `landed_window_ms` **and** \|a\| ≈ 1 g | `LANDED` |
| DESCENT → WAITING | backup: `landed_timeout_ms` passed since apogee | `LANDED_TIMEOUT` |

Notes:

- **Self-test:** the IMU's `WHO_AM_I` is `0x68` (MPU6050) or `0x70` (MPU6500), the BMP280's `chip_id` is `0x58` and the
  log file is open. If it fails, it stays in POWERED_ON and shows it with the buzzer.
- **Calibration on the rail:** when the switch closes, the rocket has to stay still for `calib_ms`. During that time the
  gyroscope bias and the reference pressure `p0` are averaged, and the result is written to the `calib` stream. If it
  moves, the calibration starts over by itself (see [Arming](#arming)). It is done on the rail (not at power-on) so that
  `p0` matches the launch point.
- **Once in flight, the switch is ignored.** It cannot be disarmed in the air.
- **No firing without [confirming the flight](#flight-confirmation).**
- **The lockout after launch** (`apogee_lockout_ms`) prevents false apogees from pressure transients during the powered
  phase. The maximum altitude starts being measured when the lockout ends, so that a transient cannot set it either.
- **The parachute orders** go out once per flight: on entering APOGEE and DESCENT, and before writing to the log, which
  may block. The state machine only decides. The controller passes them to two `IParachuteOutput`, which hide the
  mechanism, and the transition in the `state` stream is the record of the order. It does not say whether the parachute
  opened.
- **The *drogue* and the main never go out together:** if the apogee is below `main_alt_m`, the main waits
  `main_delay_ms`. The main's timeout is a backup for a failing barometer: opening it too high only makes the rocket
  drift more, but opening it too late can make it reach the ground without slowing down.
- **Boot:** the `BOOT` record in the `state` stream has `from` and `to` set to `POWERED_ON`, because the enum has no value
  for "no state".
- **If the log fails, the state machine keeps working:** it depends on the sensors, not on the log.
- |a| is the norm of the acceleration vector. It does not depend on the mounting orientation and is ≈ 1 g at rest.

## Parameters (`flight_config`)

Their defaults are in the `flight` section of [constants.jsonc](../shared/constants.jsonc), and they are provisional:
they have to be tuned with bench tests and, later, with the simulator. Each log stores in its header the values it flew
with.

| Parameter | Use |
|---|---|
| `arm_debounce_ms` | debounce of the switch |
| `calib_ms` | time standing still to calibrate on the rail |
| `use_baro` | `false` in the version [without a barometer](#without-a-barometer) |
| `pad_rest_tolerance_g` | without a barometer: how far \|a\| may stray from 1 g for the rocket to count as at rest |
| `pad_rest_ms` | without a barometer: time at rest that resets the integration, after a knock |
| `pad_level_ms` | without a barometer: time constant of the filter that takes gravity's direction on the rail |
| `calib_gyro_spread_dps` | largest difference, in °/s, between the highest and the lowest reading of each gyroscope axis during the calibration |
| `launch_g` | acceleration threshold to detect the launch |
| `launch_ms` | time it has to be sustained |
| `launch_alt_m` | barometric backup for the launch |
| `prepare_after_launch_ms` | least time from launch until the outputs that fire get ready, for example by charging the bank |
| `confirm_alt_m` | altitude the rocket has to reach before `apogee_lockout_ms` passes to confirm the flight |
| `apogee_lockout_ms` | no apogee detection after launch |
| `apogee_drop_m` | drop from the maximum altitude |
| `apogee_samples` | samples in a row that confirm the drop |
| `apogee_timeout_ms` | apogee forced by time |
| `main_alt_m` | altitude to open the main parachute |
| `main_delay_ms` | least time between the apogee and the main |
| `main_samples` | samples in a row that confirm the altitude |
| `main_timeout_ms` | main forced by time since apogee |
| `landed_alt_m` | largest altitude variation to count as landed |
| `landed_window_ms` | stability window |
| `landed_accel_tolerance_g` | largest deviation of \|a\| from 1 g to count as landed |
| `landed_gyro_dps` | without a barometer: largest rotation, in °/s, to count as landed |
| `landed_timeout_ms` | landing forced by time |

## Log rate by state

The periods are in the `rates` section of [constants.jsonc](../shared/constants.jsonc), with this prefix by state:

| State | Prefix |
|---|---|
| POWERED_ON | `powered_on_` |
| ARMED, IN_FLIGHT, APOGEE, STABILIZATION, DESCENT | `full_` |
| WAITING | `waiting_`. The IMU is not read. |

From ARMED on it logs at the full rate, so the launch is recorded without needing a pre-trigger buffer. It is the
simplest option: the wait on the rail takes space on the SD card, but there is plenty.

## Arming

**The rocket has to be at rest during the calibration.** Before the firmware checked it, 2 of 4 armings by hand on the
bench ended up with errors of 2.1 and 5.6 °/s in the gyroscope bias, and the other 2 with up to 0.25 °/s.

**How it checks:** during the calibration it keeps, for each gyroscope axis, the highest and the lowest reading. If on
any axis they are more than `calib_gyro_spread_dps` apart, the rocket moved: it discards everything averaged, the
pressure included, and counts `calib_ms` again from that sample. It arms only once a whole `calib_ms` passes without
moving.

- **It measures the spread, not the value:** the bias of a still gyroscope can be several °/s, and that is exactly what
  is calibrated. The spread does not depend on the bias, only on noise and movement.
- **It bounds the error:** the bias is the mean of the samples, so it stays within `calib_gyro_spread_dps` of any of
  them.
- **It only looks at the gyroscope:** what is calibrated is the gyroscope bias and `p0`. A push without rotation does not
  spoil them, and in practice moving the rocket by hand always rotates it somewhat.
- **It does not detect a slow, steady rotation** during the whole window, because the spread stays small. That is
  unlikely by hand.
- **If it never stays still, it does not arm**, for example with strong wind on the rail. It keeps beeping once every
  2 s even with the switch closed, and the `status` stream shows it with `arm_switch` set in POWERED_ON. How much it moves
  on the rail has to be measured, and the threshold tuned if needed: each log stores the one it used.
- In POWERED_ON the IMU is read at 10 Hz, so the window has about 20 samples.

**Arm input:** on the flight board it is a "remove before flight" plug. A plug with its tip and sleeve shorted goes into
a jack between GP14 and GND: plugged in, it disarms, and pulled out, it arms (`GpioPlugArmInput`). In this document,
"switch closed" means armed, so with the plug it means **plug out**. `main.cpp` picks the implementation:
`GpioArmInput` is a switch that arms when closed.

- **A cut wire reads as the plug out.** So that a disconnected or badly soldered jack does not arm, it only arms after
  having seen the plug in since power-on. If a wire breaks after that, the rocket arms anyway.
- **It has to be powered on with the plug in.** If it is powered on without the plug, it does not arm until the plug is
  put in and pulled out again.

1. **Before arming:** with the plug in, leave the rocket still, with 1 short beep every 2 s.
2. **Pull the plug:** gently. The calibration starts `arm_debounce_ms` later.
3. **After pulling it:** do not touch or move the rocket until you hear 2 short beeps. It takes at least
   `arm_debounce_ms` + `calib_ms`, and longer if it moved.
4. **If it moved before those 2 beeps:** there is no need to put the plug back. Just leave it still: the calibration
   starts over by itself.
5. **To disarm on the rail:** put the plug back in.

## Sounds

The buzzer and the board's LED follow the same rhythm, which depends on the state. `core/flight/indicator_pattern`
decides it, and `IIndicator` only switches on and off.

| Situation | Rhythm | What it means |
|---|---|---|
| Boot | 1 beep of 0.2 s | The board started. It sounds before the sensors and the log, so it does not depend on them. |
| POWERED_ON, self-test failed | 5 beeps per second | A sensor or the log is missing: it cannot be armed. |
| POWERED_ON | 1 short beep every 2 s | All good, not armed. |
| ARMED | 2 short beeps every 2 s | Armed, calibrated and ready. |
| IN_FLIGHT, APOGEE, STABILIZATION, DESCENT | Silence | Nobody hears it in the air, and this saves battery for the beacon. |
| WAITING | 0.5 s of sound every 2 s | Beacon to find the rocket. |

## Flight confirmation

A launch (over `launch_g` for `launch_ms`) is not enough to fire: a knock, a fall or someone jerking the rocket up also
meets it. Before `apogee_lockout_ms` ends, the rocket has to have climbed `confirm_alt_m`. If not, it goes back to ARMED
with `LAUNCH_NOT_CONFIRMED`, without firing anything, and the arm input counts again.

- **Either altitude is enough:** the barometric one or the [inertial](#without-a-barometer) one. That way a failing
  sensor cannot hold back a real flight. The inertial one is computed in both versions.
- **It is meant not to get in the way of a real flight.** In the OpenRocket model of the final rocket (H68), it passes
  10 m at 1.15 s after ignition and at 3 s it is at 98 m. In contrast, in a test on the board, a 7 g pull by hand climbed
  about 2 m.
- **The apogee by time** (`apogee_timeout_ms`) also needs the flight confirmed.

## Firing from the bank

On the Argentum board, each parachute is opened by a nichrome that the capacitor bank lights. `BankParachuteOutput`
handles it, one output per nichrome over a single `CapacitorBank`. The logic is pure, in `core/firing/bank_sequencer`,
with the parameters in the `firing` section of [constants.jsonc](../shared/constants.jsonc).

**When it charges:**

- **When the [flight is confirmed](#flight-confirmation)**, not before, and once at least `prepare_after_launch_ms`
  passed since launch (0 in flight, so it charges on confirmation). On the rail the bank is empty: a knock, a mistake or
  a software fault has nothing to light anything with. The confirmation comes a little over 1 s after ignition (H68),
  and the bank reaches 8.8 V in 0.25 s, so it is ready seconds before apogee.
- **It stays charged until apogee.** The 9 V battery makes up for what the capacitors lose (about 0.1 V/s).
- **It recharges between the drogue and the main.**
- **It stops charging on landing** (WAITING). The bank has no bleed resistor: whatever is left stays. It has to be
  treated as charged until measured.

**Each firing:**

1. **Charges** up to `min_fire_v` (6 V). If it does not get there within `max_charge_wait_ms` (2 s), it fires anyway:
   trying is better than not opening.
2. **Cuts the charge** and waits `charge_off_settle_ms` (50 ms), so that the 9 V battery does not feed the nichrome.
3. **Lights the nichrome** for `pulse_ms` (1 s). The bank empties in about 100 ms.
4. **Charges again** for the other nichrome.

**Guarantees:**

- **Never two nichromes on at once,** nor a nichrome with the charge on.
- **Each nichrome lights only once.**
- **If the main is requested during the drogue's pulse, it waits** for the end of the pulse and the recharge. With
  `main_delay_ms` at 2 s it is not needed: the drogue's pulse ends at 1.05 s and the bank is already charged when the
  request comes.
- **After the last nichrome it stops charging,** so that nobody has to handle a charged bank when recovering the rocket.

`GpioParachuteOutput`, which sets a pin high without charging anything, is still available for a LED on a breadboard.

### Bench rehearsal

The `pico2-sd-rehearsal` env tests on the table the whole path up to the nichromes: the plug, the calibration, the
launch detection, the bank's charge and both firings. **Never to fly.** It is the version without a barometer with three
changes in `main.cpp`:

| What | Flight | Rehearsal |
|---|---|---|
| Flight confirmation | climb `confirm_alt_m` (10 m) | immediate: a pull by hand is enough |
| Bank charge | on flight confirmation | **18 s** after launch, 2 s before nichrome 1 (`prepare_after_launch_ms`) |
| Drogue (nichrome 1) | apogee by the IMU | **20 s** after launch (`APOGEE_TIMEOUT`) |
| Main (nichrome 2) | `main_delay_ms` after apogee | **2 s** after nichrome 1 |

The log says `"target":"pico2-rehearsal"` in its header, so it is not mistaken for a flight. Logs from before the rename
say `"pico2-ensayo"`.

**Careful:** once armed, any pull or knock over `launch_g` for `launch_ms` starts the countdown, and the plug no longer
stops it. To abort, disconnect the 9 V battery: the firmware waits 2 s for the charge and pulses anyway, but with the
bank empty nothing happens.

## Without a barometer

The `pico2-sd-imu` env flies with the IMU alone: the barometer is not started, read or logged, and the self-test does
not ask for it. It is for a test flight whose goal is measuring the apogee, without depending on how high the rocket
gets. `main.cpp` picks it with `use_baro` set to `false`, and the version with a barometer stays the same.

| What | With a barometer | Without a barometer |
|---|---|---|
| Calibration | gyroscope bias and `p0` | only the gyroscope bias |
| Launch | acceleration, or altitude as a backup | acceleration only |
| Apogee | the altitude drops `apogee_drop_m` | the inertial vertical velocity stops being positive (`APOGEE_IMU`) |
| Main | the altitude drops below `main_alt_m` | `main_delay_ms` after apogee (`MAIN_DELAY`) |
| Landing | steady altitude and \|a\| ≈ 1 g | \|a\| ≈ 1 g and rotation below `landed_gyro_dps` for `landed_window_ms` |
| `alt_cm` in the `status` stream | barometric altitude | inertial altitude until apogee, and then it stays at that value |

The backups by time (`apogee_timeout_ms` and `landed_timeout_ms`) are the same.

**Inertial velocity** (`core/flight/inertial`):

1. **On the rail:** with \|a\| at 1 g ± `pad_rest_tolerance_g`, it takes gravity's direction with a low-pass filter and
   keeps the velocity and the altitude at 0. Only those samples count as gravity: thrust never does.
2. **From the first sample out of rest:** it rotates the attitude with the gyroscope, with its bias removed, brings the
   acceleration to the vertical, subtracts the gravity measured on the rail and integrates. It does not depend on
   `launch_g`: the H68 starts gently and vibrates around 2 g, and resetting on every sample below it lost the velocity of
   the first stretch. The velocity goes back to 0 only if the rocket stays at rest for `pad_rest_ms` in a row, as after
   a knock that did not become a launch.
3. **Result:**
   - **It works mounted any way round,** because the vertical comes from the measured gravity, not from the mounting.
   - **The error grows with time,** so it is good for the seconds between launch and apogee, not for the descent.
   - **In the simulation of the final rocket (H68)** it detected the apogee between 0 and 0.2 s after the real one,
     never before, over 10 seeds. The estimated altitude was between −1 % and +5 % of the real one (207 to 219 m,
     against 209.6 m). With a barometer it detects it about 0.7 s late.

**What it does not do:** the main opens `main_delay_ms` after the *drogue*, whatever the altitude. Opening it that high
makes the rocket drift more with the wind.

## Before connecting a parachute

`main.cpp` uses `BankParachuteOutput`: with the 9 V battery connected, the board lights the nichromes. It has already
flown once with black powder charges, on 2026-11-22 ([report](flights/README.md)).

Done:

- **Require evidence of flight:** see [Flight confirmation](#flight-confirmation).
- **Fire from the bank:** see [Firing from the bank](#firing-from-the-bank). The whole sequence was tested on the board
  with nichrome and no powder, with the [bench rehearsal](#bench-rehearsal).
- **Tune the times and altitudes** to the expected flight of the final rocket (H68), from the team's OpenRocket model.

Missing, before the next flight:

- **Do not arm with a failing IMU.** In the first flight the board armed while the IMU was not answering. The
  calibration ends once `calib_ms` passed and at least one IMU sample arrived, even if it is the only one. The self-test
  only checks that the IMU started, not that it keeps answering, so the board stayed armed for 30 s without the IMU.
- **Record the bank voltage, the VSYS voltage and the firing pulses in the log.** In the first flight the main did not
  go off, and without that data there is no way to know whether its nichrome got current.
- **Harden the apogee detection with a barometer.** A brief pressure spike after `apogee_lockout_ms` can trigger a false
  apogee with the rocket still climbing. In simulation, a veto with the IMU's integrated velocity and more confirmation
  samples helped. The version without a barometer does not have this problem.
- **Physical safety:** a physical cut of the firing power, independent of the software and the electronics, and a
  continuity test of the nichromes. Never arm pyrotechnics by software alone.

## Future

- Split IN_FLIGHT into **powered** and **coasting**. It is needed for in-flight control.
