# 0004 — Build and flash with the PlatformIO command line and Make

- Status: Accepted (tested on the Pico 2: it builds, flashes without touching BOOTSEL and shows up over serial)
- Date: 2026-10-31

## Context

Firmware has to be built and flashed on several boards (the Pi Pico 2 with the RP2350 and later, maybe, the ESP32) with a
workflow like any software project's: versioned text files, pinned dependencies and terminal commands, without
depending on each vendor's graphical IDE.

## Decision

- **PlatformIO Core (CLI)** as the build system: a `firmware/platformio.ini` with one env per board. It downloads each
  board's compiler and libraries per project.
- **A `Makefile` at the root** as the interface: `make build`, `make flash`, `make monitor`, with `BOARD=<env>`.
- **Platforms pinned** to a version or a commit, as in a lockfile.
- **RP2350:** the official PlatformIO platform has no RP2350 boards, so the `maxgerhardt/platform-raspberrypi` fork is
  used with the `arduino-pico` core, which is what that core documents.

Alternatives rejected:

- **Arduino IDE / arduino-cli:** simple, but with no native env to run tests on the PC.
- **One SDK per vendor** (pico-sdk, ESP-IDF): more control, but each new board brings another build system and the
  common Arduino layer is lost.
- **Zephyr:** good hardware abstraction, but its learning curve is steep for this stage.

## Consequences

- One project and the same commands for every board; VS Code is optional.
- It depends on a third-party fork for the RP2350. This is mitigated by pinning the commit. If the fork is abandoned,
  the way out is `arduino-cli` or `pico-sdk` with CMake: `core` and `cgslog` do not depend on the build tool.
- When the ESP32 arrives, which platform to use has to be reviewed again.
- Docker is not used to flash firmware, because it complicates USB access. It is useful for building in CI.
