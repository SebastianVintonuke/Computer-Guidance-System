# tools

PC tools in TypeScript. They require Node 24 or newer, which runs TypeScript directly: nothing has to be installed or
built to use them.

## Log decoder

Reads a log according to [SPEC.md](../log-format/SPEC.md), from a file or from a pipe. A `.BIN` and a live board show up
in the same format.

```bash
cgs decode CGS00001.BIN               # one line of text per record
cgs decode CGS00001.BIN --out flight/ # one CSV per stream: flight/imu0.csv, flight/baro0.csv, ...
cat CGS00001.BIN | cgs decode         # the same, through a pipe
```

`cgs` is `node --disable-warning=ExperimentalWarning tools/src/cli.ts`, from the repo root. Each record is a line with
its time in seconds, its stream, its raw values (enums and bits, by name) and its SI values:

```text
1.000000 imu0 ax=0 ay=0 az=2048 gx=0 gy=0 gz=164 | ax_ms2=0.0000 ay_ms2=0.0000 az_ms2=9.8066 gx_rads=0.0000 gy_rads=0.0000 gz_rads=0.1745 a_g=1.0000 saturated=0
1.020000 state from=POWERED_ON to=ARMED reason=ARM_SWITCH_ON
```

The lines go to stdout, so they can be filtered with pipes. At the end, on stderr, comes a summary with the number of
records per stream, the longest time gap and the dropped bytes.

A log from an earlier version of the format is still read, with a warning on stderr, because its values may be wrong
([ADR 0009](../docs/adr/0009-older-log-versions-with-a-warning.md)). One from a newer version is rejected.

**Known bug:** the board's time (`micros()`) wraps back to 0 every 71.6 min, and the decoder corrects that jump
separately for each stream. In a longer log, the rare streams (`state`, `calib`) can end up shifted by multiples of
4294.967 s. It has to be corrected on a single clock, in file order, as the analysis of the
[first flight](../docs/flights/README.md) did.

## Watching a board live

`make monitor` puts the port in binary mode and connects it to the decoder. To filter or save, build the pipe by hand:

```bash
(stty raw -echo; exec cat) < /dev/ttyACM0 | cgs decode | grep --line-buffered -E ' (state|status) '
(stty raw -echo; exec cat) < /dev/ttyACM0 | tee flight.BIN | cgs decode
```

The firmware sends the header only once, at boot. That is why the pipe has to be opened before the 30 s the board waits
run out, and if it closes, the board has to be restarted to read it again.

## Structure

- **Generic decoder** ([decoder.ts](src/decoder.ts)): reads any stream from the header, without knowing the sensor, even
  if the bytes arrive in pieces. It does not depend on Node, because the [web viewer](../viewer/README.md) uses it in the
  browser.
- **Per-model converters** ([models/](src/models/)): one for each document in [sensors/](../log-format/sensors/).
  [convert.ts](src/convert.ts) passes them the bias and the reference pressure from the `calib` stream.
- **Output format** ([format.ts](src/format.ts)) and **CLI** ([cli.ts](src/cli.ts)).
- **Constants** ([generated_constants.ts](src/generated_constants.ts)): generated from
  [constants.jsonc](../shared/constants.jsonc). They do not include the flight configuration, which is always read from
  the log's header.

## Tests

The tests run against [fixtures/](../log-format/fixtures/) and against each sensor's test vectors.

```bash
make test                     # from the root: the firmware first, which regenerates the fixtures
npm --prefix tools test       # only the decoder
npm --prefix tools install    # once, to be able to check types
npm --prefix tools run check  # checks types with tsc
```
