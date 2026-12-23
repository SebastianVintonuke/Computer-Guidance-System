# 0010 — The microSD card is written from the second core

- Status: Accepted
- Date: 2026-11-02

## Context

With `SdLogSink` in the same loop as the sensors, each `sync()` of the card held everything up. In the first bench log,
armed and for 3 minutes, the IMU had to be read every 10 ms, but there were 102 intervals over 15 ms and the longest was
27.9 ms. The gaps fell right on each second's `sync()`. Some cards stall for 100 to 250 ms, and that would also hold up
the flight decisions.

The RP2350 has two cores, and the architecture had already planned for the split ([architecture.md](../architecture.md)).

## Decision

- **Core 0 monitors:** sensors, state machine and log. **Core 1 writes the card.**
- **A queue between the two:** `ByteQueue`, a circular byte buffer with a single producer and a single consumer. Each
  side advances its own atomic counter, so neither waits nor takes a lock.
- **The queue is another `ILogSink`:** `QueuedLogSink` wraps the real storage. Its `write()` copies into the queue and
  its `sync()` leaves a request, without waiting. `pump()`, on core 1, writes to the card in 512 B blocks and serves the
  requested `sync()` calls.
- **If the queue fills up, whole records are dropped** and the bytes are counted. The sensors and the decisions never
  wait.
- **One owner per peripheral:** I2C and USB, core 0. SPI and the card, core 1, after `begin()` opens the file on core 0,
  because the header needs the session number.
- The queue is 32 KB, about 13 s of log at the full rate.

## Consequences

- **Gained:** on the same bench, the longest interval of the armed IMU dropped to 10.01 ms, with none over 12 ms. In a
  30-minute test, the card stalled for up to 128 ms, and even so the IMU did not go over 10.18 ms nor the queue over
  541 B.
- **Lost:** there is concurrent code. It is confined to `lib/logqueue/`, which is pure and has native tests, including
  one with two threads. The PC orders memory more strictly than the RP2350, so that test does not replace the one on
  the board.
- **Unchanged:** the core, `cgslog`, the controller and the format. With the console (`pico2`) there is no queue.
- **The simulator uses the same queue**, with `pump()` on the same thread after each pass, and warns if bytes were
  dropped.
- **Pending:** record the dropped bytes in the log, so they do not have to be inferred from the gaps.
