# log-format

Definition of the flight log format, independent of any language. It lives outside `firmware/` because several programs
use it:

| Program | Role | Implementation |
|---|---|---|
| Firmware (C++) | writes | `firmware/lib/cgslog/` |
| Tools (TypeScript) | read | `tools/` |
| Web viewer | reads | `viewer/`, with the decoder in `tools/` |
| Replay simulator (future stage) | reads | — |

## Contents

- [SPEC.md](SPEC.md): the container (JSON header, records, CRC, reader rules and versioning). It is the source of truth.
- [sensors/](sensors/): one document per sensor model, with raw fields, configuration, conversion to SI and test
  vectors.
- [fixtures/](fixtures/): reference `.BIN` files, each with a `.expected.json` that says what it has to decode to. The
  firmware's writer generates them in the native tests (step 1.3 of the [roadmap](../docs/roadmap.md)).

Fixtures:

| File | Tests |
|---|---|
| `minimal.BIN` | header + one record of each stream |
| `truncated.BIN` | the last record cut in half (power cut) |
| `corrupt.BIN` | garbage bytes and an invalid CRC in the middle (resynchronization) |

Every `make test` generates them again, and they come out identical as long as the writer does not change. Each
`.expected.json` has `format_version`, `header_size`, `session`, `records` (the valid records, in order, with their raw
values), `discarded_bytes` (the ones dropped while resynchronizing) and `incomplete_tail_bytes` (the incomplete record
at the end).

## How to change the format

1. Edit [SPEC.md](SPEC.md). If the container changes, bump `format_version`; if only streams or fields are added, there
   is no need.
2. Update [constants.jsonc](../shared/constants.jsonc) if a container value changes, update the C++ writer and
   regenerate the fixtures.
3. Update the TypeScript decoder until it reads the new fixtures. Logs from earlier versions open with a warning
   ([ADR 0009](../docs/adr/0009-older-log-versions-with-a-warning.md)).
4. All in the same commit.

To add a new sensor, add `sensors/<model>.md` and its converters. The container does not change.
