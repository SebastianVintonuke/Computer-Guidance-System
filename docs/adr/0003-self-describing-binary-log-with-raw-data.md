# 0003 — Self-describing binary log with raw data

- Status: Accepted
- Date: 2026-10-30

## Context

The flight log is the basis of everything else: analysis, replay in a simulator and 3D visualization. It has to be
written from an Arduino Nano (2 KB of RAM, 32 KB of flash) at about 100 Hz to a microSD card. It also has to stay
useful when sensors change or are added, and when the conversion and estimation algorithms improve.

## Decision

The format described in [SPEC.md](../../log-format/SPEC.md) is adopted:

1. **JSON header + binary records.** The header describes each stream: model, typed fields, configuration and
   calibration. Each record is `0xA5 | id | payload | crc8`.
2. **Raw data:** ADC counts as they come out of the sensor, with everything needed to convert them in the header.
3. **The decisions too:** the state transitions, the altitude computed on board and the calibration on the rail are
   recorded, to compare on board against recomputed.
4. The spec defines **only the container**. The sensors are described in the file itself.

Alternatives rejected:

- **CSV:** AVR's `sprintf` does not format `float`, it takes about 3 times the space, is slow and does not detect
  corruption.
- **Protobuf / nanopb, CBOR, MessagePack:** they cost flash on the Nano and solve nothing the self-describing header
  does not.
- **Storing SI units as `float`:** twice the space, loses information and ties the log to the conversion that existed
  on the day of the flight.

## Consequences

- Adding a sensor, or a second unit of the same one, means adding a stream. The spec and the decoder do not change.
- Old flights can be reprocessed with new conversions and algorithms.
- A converter per model has to be kept in C++ and in TS, with shared test vectors.
- The stage 1 JSON header takes ~1.5 KB (already minified): the fixed strings go in flash (`PROGMEM`) and it is written
  once per file, in 3 sectors (`header_size = 1536`).
- Each record has its own CRC: a corrupt sector loses only the affected records, and the reader resynchronizes.
- The same framing works for radio telemetry in the future.
