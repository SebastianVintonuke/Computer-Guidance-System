# 0005 — The Pi Pico 2 replaces the Arduino Nano as the first board

- Status: Accepted
- Date: 2026-10-31

## Context

Stage 1 was planned for an Arduino Nano (2 KB of RAM, 5 V). The first board available is a Raspberry Pi Pico 2 H
(RP2350: 520 KB of RAM, 4 MB of flash, 150 MHz, 3.3 V). The Nano is dropped; it does not stay as a secondary target.

## Decision

The Pico 2 is the stage 1 board (`firmware/targets/pico2`, env `pico2`). The constraints that existed only because of
the Nano are removed from the docs: strings in `PROGMEM`, the RAM budget and the 32-bit pressure compensation.

What still makes sense for other reasons stays:

- **Only `float` in the core:** the FPU is single precision.
- **No dynamic memory in the core:** now the reason is reliability in flight.
- **Log format (ADR 0003):** unchanged. CSV would now be possible, but the binary format is still more compact, detects
  corruption and does not lose data.
- **C++ with PlatformIO (ADR 0002):** unchanged. The Nano was the main reason to reject Rust and part of the reason to
  reject MicroPython, but the core being reusable on the PC, and the fact that it already works, still hold.

## Consequences

- **The electronics move to 3.3 V.** The modules and the wiring change: see [hardware/](../../hardware/README.md).
- There is room for improvements that did not fit before: a RAM buffer to absorb the SD card's latency, using the
  second core to write, higher sample rates and more expensive estimators.
- ADRs 0002 and 0003 mention the Nano as historical context and are not edited.
