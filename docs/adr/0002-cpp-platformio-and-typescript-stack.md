# 0002 — Firmware in C++/PlatformIO, tools in TypeScript

- Status: Accepted
- Date: 2026-10-30

## Context

The hardware is going to change: Arduino Nano (AVR), then Pi Pico (RP2040) and ESP32. The flight logic has to build for
all those boards and also for the PC, to test it and replay flights. The PC tools (decoding logs and, later, the 3D web
viewer) run on Node and in the browser.

## Decision

- **Firmware:** C++ with PlatformIO. A single project with one env per board, plus a `native` env for tests and
  simulation.
- **Tools and viewer:** TypeScript.

Alternatives rejected:

- **Rust (embassy / embedded-hal):** good hardware abstraction, but AVR support (the Nano) is experimental.
- **MicroPython:** does not run on the Nano, is slow for 100 Hz loops, and the core cannot be reused on the PC.
- **Python for the tools:** good for numerical analysis, but it would force rewriting the decoder in TS for the web
  viewer.

## Consequences

- PlatformIO builds for AVR, RP2040 and ESP32 from the same project, and its `native` env lets the core be tested
  without hardware.
- The TypeScript decoder is shared between the CLI and the web viewer.
- **The sensor conversions are duplicated** (C++ on board, TS on the PC). This is mitigated with test vectors shared in
  [log-format/sensors/](../../log-format/sensors/). Later the core could be compiled to WebAssembly to avoid the
  duplication.
