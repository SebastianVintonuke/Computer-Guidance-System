# hardware

Components, wiring and hardware constraints of each stage. The schematics (KiCad), photos and the detailed bill of
materials will also go here.

## Stage 1 — The Argentum board

The flight board is the team's: a single single-sided board, etched by hand, with through-hole components, that runs
along the tube. It holds everything below, including the firing circuit. The batteries go off the board. Its KiCad
design is not in this repo yet.

## Bill of materials

| Component | Notes |
|---|---|
| Raspberry Pi Pico 2 H (RP2350) | 520 KB of RAM, 4 MB of flash, 150 MHz, dual core. **3.3 V** logic. |
| 6-axis IMU, I2C | The board's is an MPU6500 (`WHO_AM_I` 0x70), not an original MPU6050. The driver accepts both. |
| BMP280 | Barometer, I2C, 3.3 V. It did not fly: see [warnings](#warnings). |
| microSD module over SPI | **3.3 V, without a regulator.** It flew with an SD/TF Board V1.6.2. A FAT32 card of 32 GB or less, from a known brand. |
| Audio jack and "remove before flight" plug | Arms the rocket. The plug has its tip and sleeve shorted. See [Arming](../docs/state-machine.md#arming). |
| Active buzzer | Alerts and recovery beacon. Check that it sounds at the battery's voltage, 3 V to 4.2 V. |
| NPN transistor | For example 2N3904, BC547 or 2N2222. Switches the buzzer on. |
| 1 kΩ and 10 kΩ resistors | For the buzzer's transistor |
| 1N4148 diode | Only if the buzzer is a magnetic one |
| Capacitor bank, with its 9 V battery | Lights the parachutes' nichromes. See [Firing circuit](#firing-circuit). |
| One MOSFET and one phase LED per nichrome | The LED lights together with its nichrome, so the firing can be seen without charges too. |
| 1S LiPo battery (3.7 V) to `VSYS` | `VSYS` accepts 1.8 to 5.5 V. See warnings. |

## Wiring

All of this worked on the board and in the 2026-11-22 flight, except the BMP280. The buses are the ones `arduino-pico`
uses by default for `Wire` and `SPI`, so they need no configuration. The pins are in
[board_pins.h](../firmware/targets/pico2/board_pins.h).

| Function | GPIO | Physical pin | Notes |
|---|---|---|---|
| I2C SDA | GP4 | 6 | IMU (`0x68`) and BMP280 (`0x76`) on the same bus |
| I2C SCL | GP5 | 7 | |
| IMU INT | GP6 | 9 | Reserved, to use the FIFO in the future. The Argentum board does not connect it. |
| Arm plug | GP14 | 19 | `INPUT_PULLUP`. With the plug in it reads GND and disarms; pulled out, it arms. A cut wire reads as the plug out. |
| Buzzer | GP15 | 20 | Through a transistor. See [Buzzer](#buzzer). |
| SD MISO | GP16 | 21 | |
| SD CS | GP17 | 22 | |
| SD SCK | GP18 | 24 | |
| SD MOSI | GP19 | 25 | |
| Nichrome 1, drogue | GP20 | 26 | Gate of its MOSFET and phase LED. See [Firing circuit](#firing-circuit). |
| Nichrome 2, main | GP21 | 27 | |
| Bank charge | GP22 | 29 | High, the 9 V battery charges the bank. `main.cpp` sets it low before anything else. |
| Bank voltage | GP26 (ADC0) | 31 | Through an 18 kΩ over 10 kΩ divider |
| Status LED | GP25 | — | The board's own |
| 3.3 V for the modules | `3V3(OUT)` | 36 | Powers the IMU, the BMP280 and the SD card |
| Battery | `VSYS` | 39 | |
| GND | GND | 38 | There are several; all the modules share ground |

The board also routes GP7, GP8 and GP9 to its firing circuit, but the firmware does not use them.

## Buzzer

The buzzer does not go straight to the pin, because it can draw more current than a GPIO should supply. The pin
switches a transistor on, and the transistor switches the buzzer on. It is powered from `VSYS` so that the noise when it
switches on does not reach the sensors' 3.3 V.

```text
VSYS (pin 39) ────────────────┬───────────┐
                              │ +         │ cathode (the band)
                           [buzzer]    [1N4148]   only if magnetic
                              │ −         │ anode
                              ├───────────┘
                              │
                              C
GP15 (pin 20) ──[1 kΩ]──┬──── B   NPN transistor
                        │     E
                     [10 kΩ]  │
                        │     │
GND (pin 18) ───────────┴─────┘
```

- **1 kΩ resistor:** limits the current out of the pin.
- **10 kΩ resistor:** keeps the transistor off while the pin is not configured, for example at boot.
- **Transistor legs:** the order of C, B and E changes with the model. Check it in its datasheet.
- **Buzzer polarity:** the positive is usually marked with `+` and is the longer leg. Reversed, it does not sound.
- **Volume:** with USB, `VSYS` is close to 5 V, and with the battery it drops to about 3 V to 4.2 V, so it may sound
  quieter. Test it with the battery too.

## Firing circuit

Each parachute opens with a black powder charge that a nichrome lights. The current comes from a capacitor bank (about
23.5 mF), charged by a separate 9 V battery, not the LiPo.

- **Charge:** GP22 switches on the switch between the 9 V battery and the bank. The bank reaches about 8.8 V in 0.25 s.
- **Measurement:** GP26 reads the bank voltage through the 18 kΩ over 10 kΩ divider. The ADC tops out at 9.24 V, so the
  bank may be a little higher than what is read.
- **Firing:** GP20 or GP21 switch on their nichrome's MOSFET, which empties the bank in about 100 ms. In the bench
  tests each nichrome had a peak of 12 to 18 A, and VSYS did not drop below 4.1 V.
- **No bleed resistor:** the bank is slow to lose its charge, about 0.1 V/s. Treat it as charged until measured.

When the firmware charges and how it fires: [Firing from the bank](../docs/state-machine.md#firing-from-the-bank).

## Warnings

- **Everything at 3.3 V.** Do not connect modules to 5 V: with a single 3.3 V rail the I2C pull-ups end up at the right
  voltage.
- **SD modules meant for 5 V:** many carry a regulator that needs about 5 V at its input and may not work powered with
  3.3 V. A module without a regulator is better. The HW-125 we already have is of this kind: it is only good for the
  bench, powered from `VBUS`. There is no 5 V in flight, so a 3.3 V module is needed.
- **BMP280:** with `SDO` to GND it answers at `0x76`, which is what the firmware assumes. With `SDO` to 3.3 V it answers
  at `0x77`. On the Argentum board, with the module in, SDA and SCL stayed at 0 and no sensor answered. Without it, the
  IMU answered fine. That is why the first flight used the version without a barometer.
- **USB and the BMP280 do not fit at the same time** on the Argentum board.
- **IMU wiring:** on the rail of the first flight it stopped answering over I2C four times, and recovered by itself. It
  has to be secured before the next one.
- **Landing impact:** in the first flight the impact tore the SD card reader off the board.
- **USB and battery at the same time:** USB also powers `VSYS`. Put a Schottky diode between the battery and `VSYS` so
  that they are not connected directly. The versions of the Argentum board design that were reviewed did not have it:
  until that is confirmed, do not connect both at once.
- **SD card latency:** some cards stall for 100–250 ms when writing. If the same loop reads sensors and writes, samples
  are lost, and the timestamps make it visible. Mitigations, from the simplest to the most complex:
  1. A known-brand card and a preallocated file.
  2. A circular buffer in RAM, which there is now plenty of.
  3. Write the SD card from the second core and leave the first one for the sensors and the flight logic. That is what
     the firmware does ([ADR 0010](../docs/adr/0010-the-sd-card-is-written-from-the-second-core.md)).

## Resource use

The flight version (`pico2-flight`) takes about 88 KB of flash and about 52 KB of RAM, 32 KB of it for the log queue.
Memory and flash are not a design constraint at this stage. What does have to be watched is **time**: in a 30-minute
armed test, the loop took at most 0.54 ms, the card stalled for up to 128 ms and the IMU had no interval longer than
10.18 ms.
