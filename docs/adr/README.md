# Architecture Decision Records

An ADR records an important design decision: its context, what was decided and what follows from it. ADRs are not
edited once accepted. If a decision changes, a new ADR is written that supersedes the old one.

## Index

| # | Decision | Status |
|---|---|---|
| [0001](0001-monorepo.md) | Monorepo with one folder per system | Accepted |
| [0002](0002-cpp-platformio-and-typescript-stack.md) | Firmware in C++/PlatformIO, tools in TypeScript | Accepted |
| [0003](0003-self-describing-binary-log-with-raw-data.md) | Self-describing binary log with raw data | Accepted |
| [0004](0004-build-and-flash-with-platformio-cli-and-make.md) | Build and flash with the PlatformIO command line and Make | Accepted |
| [0005](0005-pico-2-replaces-the-nano.md) | The Pi Pico 2 replaces the Arduino Nano as the first board | Accepted |
| [0006](0006-microsd-for-the-log-not-internal-flash.md) | The log goes on a microSD card, and the internal flash is dropped | Accepted |
| [0007](0007-body-z-axis-toward-the-nose.md) | The body z axis points to the nose | Accepted |
| [0008](0008-single-source-for-constants.md) | A single source for constants | Accepted |
| [0009](0009-older-log-versions-with-a-warning.md) | Logs from older versions open with a warning | Accepted |
| [0010](0010-the-sd-card-is-written-from-the-second-core.md) | The microSD card is written from the second core | Accepted |

## Template

```markdown
# NNNN — Title

- Status: Proposed | Accepted | Superseded by NNNN
- Date: YYYY-MM-DD

## Context
What the problem is and what constraints exist.

## Decision
What was decided.

## Consequences
What is gained, what is lost and what is left pending.
```
