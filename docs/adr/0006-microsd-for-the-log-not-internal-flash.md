# 0006 — The log goes on a microSD card, and the internal flash is dropped

- Status: Accepted
- Date: 2026-11-01

## Context

The log is written through the `ILogSink` port, so the rest of the firmware does not depend on where it is stored.
Storing it in the 4 MB of internal flash of the Pi Pico 2 H, on LittleFS, was evaluated so as not to need an extra
module. It was implemented, without testing it on the board, and withdrawn because it is not going to be used in flight
and has problems of its own:

- **Pauses:** the chip cannot run code from flash while erasing it, so the whole firmware stops, including the other
  core. At the full rate a 4 KB sector would be erased about every 1.7 s, and each erase usually takes tens of ms.
- **Capacity:** about 25 minutes at the full rate in 3.5 MB, counting the wait on the rail.
- **Download:** the logs only come out over USB, with the board in BOOTSEL mode, and have to be erased by hand.

## Decision

- **In flight, the log goes on a microSD card over SPI**, as another implementation of `ILogSink`.
- **Meanwhile, the bench uses `SerialLogSink`**, which sends the log's bytes over the USB serial port, in the same format
  as a file. It lets `cgslog` and the decoder be tested without extra hardware. The port carries only the log, and
  [`cgs decode`](../../tools/README.md) turns it into text through a pipe.

## Consequences

- **No flying until the SD card is there:** `SerialLogSink` stores nothing and depends on the USB cable. If nobody opens
  the port, its `begin()` fails and the self-test prevents arming.
- **The port alters the timing:** sending takes time, and it can block for up to 1 s if the PC stops reading. It is good
  for seeing what is recorded, not for measuring gaps or the loop's duration.
- **Left for the SD card:** the power-cut test, the write latency and the use of both cores. With the SD card, waiting
  for the card only slows down the core that stores, so splitting the work across two cores works directly.
- **Changing the storage does not touch** `cgslog`, the controller or the core: only `main.cpp`.
