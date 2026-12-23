# Flights

Each flight has its own folder, named after the date. Inside are the log from the SD card (`.BIN`), the report for the
team (`report.tex` and `report.pdf`), and the data and the script it was built from.

| Date | Rocket | Firmware | Log | Result |
|---|---|---|---|---|
| [2026-11-22](2026-11-22/) | Argentum 1, H68 motor, launched with ACEMA | `pico2-vuelo` (`6cd7c29`), without a barometer | `CGS00006.BIN` | About 155 m. No parachute opened. |

The env `pico2-vuelo` is called `pico2-flight` today; the log keeps the name it flew with.

## 2026-11-22: first flight

The full report is in [report.pdf](2026-11-22/report.pdf). [trajectory.py](2026-11-22/trajectory.py) generates
`trajectory.csv`, `events.csv` and `data.tex` from the log. Times are counted from motor ignition.

**What worked:**

- **Arming:** with the "remove before flight" plug, and the board armed for 105 s on the rail.
- **Launch:** detected at 0.46 s and confirmed at 1.25 s, at 10 m.
- **Apogee:** the IMU estimated the maximum altitude at about 155 m at 6.78 s, and the firmware detected the apogee
  0.04 s later. OpenRocket predicted 211 m. The difference comes from a tilted trajectory, about 70° by apogee, and a
  shorter burn than the model's.
- **Drogue firing:** the charge went off 0.28 s after the order, with a 9.25 g peak.
- **Log:** recorded completely up to the impact. A replay through the core's code reproduces exactly the same decisions.

**What failed:**

- **The drogue did not slow the rocket down.** The charge went off, but the acceleration stayed near 0 g: the parachute
  did not come out or did not open.
- **The main did not go off.** The firmware gave the order at 8.82 s, but no jolt shows up in the acceleration.
- **The rocket fell freely,** at about 25 m/s and spinning at about 400 °/s. The impact tore the SD card reader off the
  board, and the last stretch of the log that was in the buffer was lost.

**Problems found in the log**, to solve before the next flight:

1. **Armed with a failing IMU.** On the second arming of the day the plug was pulled while the IMU was not answering.
   The board armed with the first sample that came back, 25 s later, because the calibration only asks for one sample
   once `calib_ms` has passed. Then it stayed armed for 30 s without the IMU, because the self-test only checks that the
   IMU started, not that it keeps answering.
2. **The IMU stopped answering over I2C** four times on the rail: 8 s, 19.5 min, 5 min and 7 min. It recovered by
   itself each time and worked fine in flight. The wiring has to be secured.
3. **Nobody knows what happened with channel 2** (GP21, the main's). The log stores neither the bank voltage nor the
   pulses, so there is no way to tell whether the nichrome got current.
4. **`cgs decode` unwraps `micros()` wrongly** in logs longer than 71 min. It does it separately for each stream, and the
   rare streams (`state`, `calib`) end up shifted by multiples of 4294.967 s. The flight analysis did it once, in file
   order.

**Next steps:**

- Fix the arming (1).
- Secure the IMU wiring (2).
- Check channel 2 (3).
- Record the bank voltage, the VSYS voltage and the firing pulses in the log (3).
- Fix the decoder (4).
- Have the team review why the drogue did not open.
