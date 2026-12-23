# 0008 — A single source for constants

- Status: Accepted
- Date: 2026-11-02

## Context

Some values were repeated by hand: gravity, the MPU6050's sensitivities and the sync byte, in C++ and in TypeScript; the
sample rates, in `ratesFor()` and in the log header; the flight parameters, in the code and in the documentation. They
matched, but nothing warned if they stopped matching. For example, a new `reason` could be left out of the header without
any test failing.

## Decision

- **A single source:** `shared/constants.jsonc` holds what changes with the flight configuration and what the firmware
  and the decoder share. It is JSONC so that each value can be commented.
- **Generation:** `shared/generate_constants.py` generates a `.h` for the firmware on every build, and a versioned `.ts`
  for `tools/`, which thus keeps working without installing or building anything. `make test` fails if the `.ts` is
  stale.
- **No loose numbers in the code:** every value has a named constant. If a single file uses it, it stays in that file;
  if it is shared, in a `.h`.
- **Vendor values:** registers and identifiers go with their sensor's driver, because they do not depend on the board.
  Pins go with their board.
- **The documentation names the flight parameters** and links to the source, without repeating their values.
- **A flight's configuration is always read from its log's header**
  ([ADR 0003](0003-self-describing-binary-log-with-raw-data.md)). An old flight flew with its own thresholds. That is why
  the generated `.ts` does not include `flight` or `rates`.

Exceptions:

- **Documents with values:** `log-format/SPEC.md` and `log-format/sensors/`, which are a contract independent of the code
  and include test vectors; the ADRs, which are historical; the wiring in `hardware/`; and observed measurements.
- **Code with numbers:** trivial ones such as `0` or `1`, and the coefficients of a datasheet formula, which only make
  sense inside it.
- **Independent checks:** the tests, their vectors and the simulation's fake sensors keep their own values. If they read
  the same source, a wrong value would pass anyway.

## Consequences

- **Gained:** changing a shared value is done in one place, and the copies cannot drift apart.
- **Lost:** building requires a generation step, written in Python, which PlatformIO already needs in order to work.
- **Changing the format:** the file only holds the current version's values. If `format_version` changes one, the
  decoder has to keep the old value to go on reading old logs. Also, `SPEC.md` is updated by hand in the same commit.
- **Tuning thresholds and rates:** can make the tests that pin the defaults fail, and that is intentional. If the rates
  change, the fixtures change too, because their header declares `rate_hz`.
- **No automatic check:** the rule about numbers and `.md` files is kept by review. The shared copies do disappear,
  because they come from the source.
