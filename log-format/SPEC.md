# CGS log format — specification v1

Status: **draft** (stage 1). The source of truth for the format. The firmware's writer (`firmware/lib/cgslog/`) and the
tools' decoder (`tools/`) implement this document and are validated against the files in [fixtures/](fixtures/).

## 1. Principles

1. **Self-describing.** The file explains its own contents. A decoder that has never seen a given sensor can read its
   records.
2. **Raw data.** The counts are stored as each sensor delivers them, plus everything needed to convert them to physical
   units. The conversion is done on board (to decide) and on the PC (to analyze), never "in the log".
3. **Container and contents kept apart.** This spec defines only the container: header, records and types. Which
   sensors there are and which fields they have is declared by the firmware in the header. How to convert each model to
   SI is in [sensors/](sensors/).
4. **Header vs. records.** The header holds what is known when the file is opened (firmware, sensors, configuration,
   factory calibration, thresholds). What is learned later goes in as a record: calibration on the rail, state
   transitions and estimates.

## 2. File structure

```
offset          contents
0               magic "CGSL" (4 ASCII bytes)
4               format_version  u16
6               header_size     u16   (total header bytes, a multiple of 512)
8               UTF-8 JSON terminated by '\0', padded with 0x00 up to header_size
header_size     records, one after another, until the end of the file
```

- All multibyte integers are **little-endian**. The RP2350 and the ESP32 are natively.
- `header_size` is a multiple of 512 so that the records start aligned to an SD card sector. If the JSON does not fit
  in 512 bytes, 1024, 1536, etc. are used.
- `format_version` is `1` for this spec.

## 3. JSON header

A JSON object with these top-level keys:

| Key | Required | Contents |
|---|---|---|
| `fw` | yes | `name`, `ver`, `git` (short hash), `target` (for example `"pico2"`) |
| `session` | yes | `boot`: session number, the same as the file's (`CGS00042.BIN` → 42). The board has no battery-backed clock, so there is no date. |
| `time` | yes | Time base of the records: `field` (`"t"`), `unit` (`"us"`), `source` (`"micros"`), `bits` (`32`) |
| `streams` | yes | List of stream descriptors (section 4) |
| `enums` | no | Dictionary `name → [labels]`; the index is the numeric value |
| `flight_config` | no | Thresholds and times the state machine ran with ([state-machine.md](../docs/state-machine.md)) |

Readers **ignore unknown keys**. This lets information be added without breaking anything.

### Full example (stage 1)

```json
{
  "fw": {"name": "cgs", "ver": "0.1.0", "git": "8b7076f", "target": "pico2"},
  "session": {"boot": 42},
  "time": {"field": "t", "unit": "us", "source": "micros", "bits": 32},
  "streams": [
    {
      "id": 1, "name": "imu0", "model": "MPU6050", "rate_hz": 100,
      "fields": "t:u32,ax:i16,ay:i16,az:i16,gx:i16,gy:i16,gz:i16",
      "config": {"addr": 104, "accel_fs_g": 16, "gyro_fs_dps": 2000, "dlpf_cfg": 3},
      "mount": "+X+Y+Z"
    },
    {
      "id": 2, "name": "baro0", "model": "BMP280", "rate_hz": 25,
      "fields": "t:u32,p_raw:u32,t_raw:u32",
      "config": {"addr": 118, "osrs_p": 8, "osrs_t": 1, "filter": 4},
      "calib": {
        "T": [27504, 26435, -1000],
        "P": [36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000]
      }
    },
    {
      "id": 3, "name": "state",
      "fields": "t:u32,from:u8,to:u8,reason:u8",
      "enums": {"from": "state", "to": "state", "reason": "reason"}
    },
    {
      "id": 4, "name": "status", "rate_hz": 10,
      "fields": "t:u32,alt_cm:i32,flags:u8",
      "bits": {"flags": ["arm_switch", "imu_ok", "baro_ok", "log_ok"]}
    },
    {
      "id": 5, "name": "calib",
      "fields": "t:u32,gx_bias:i16,gy_bias:i16,gz_bias:i16,p0_pa:u32"
    }
  ],
  "enums": {
    "state": ["POWERED_ON", "ARMED", "IN_FLIGHT", "APOGEE", "STABILIZATION", "DESCENT", "WAITING"],
    "reason": ["BOOT", "ARM_SWITCH_ON", "ARM_SWITCH_OFF", "LAUNCH_ACCEL", "LAUNCH_BARO",
               "APOGEE_BARO", "APOGEE_TIMEOUT", "APOGEE_ACTION_DONE", "LANDED", "LANDED_TIMEOUT",
               "MAIN_ALTITUDE", "MAIN_TIMEOUT", "APOGEE_IMU", "MAIN_DELAY", "LAUNCH_NOT_CONFIRMED"]
  },
  "flight_config": {
    "use_baro": true, "launch_g": 3.0, "launch_ms": 100, "launch_alt_m": 20,
    "apogee_lockout_ms": 3000, "confirm_alt_m": 10.0, "prepare_after_launch_ms": 0, "apogee_drop_m": 2.0, "apogee_samples": 5, "apogee_timeout_ms": 25000,
    "main_alt_m": 150, "main_delay_ms": 1000, "main_samples": 5, "main_timeout_ms": 30000,
    "landed_alt_m": 2.0, "landed_window_ms": 5000, "landed_accel_tolerance_g": 0.2, "landed_timeout_ms": 600000,
    "arm_debounce_ms": 200, "calib_ms": 2000, "calib_gyro_spread_dps": 1.0
  }
}
```

## 4. Stream descriptor

A *stream* is a sequence of records with the same shape. It usually matches a sensor or a kind of data the firmware
produces.

| Key | Required | Contents |
|---|---|---|
| `id` | yes | Integer 1–254, unique in the file. The values 0 and 255 are reserved. |
| `name` | yes | Unique, readable name: `imu0`, `baro0`, `state`… With two identical sensors: `imu0`, `imu1`. |
| `fields` | yes | List of `name:type` fields separated by commas. Defines the payload (section 5). |
| `model` | no | Sensor model (`MPU6050`, `BMP280`). Tells the decoder which converter to use. If it has none, it is a stream of the firmware's own. |
| `rate_hz` | no | Largest nominal rate. Informative only: the real rate is deduced from `t` and may vary with the state. |
| `config` | no | The sensor's configuration needed to convert the data (ranges, filters, address). Depends on the model. |
| `calib` | no | Factory calibration read from the sensor. Depends on the model. |
| `mount` | no | Mounting orientation (section 4.2). |
| `enums` | no | Field → name of a top-level enum. |
| `bits` | no | Field → list of bit names (bit 0 first). |

### 4.1 Fields

- Valid types: `u8 i8 u16 i16 u32 i32 f32` (1, 1, 2, 2, 4, 4 and 4 bytes; `f32` is IEEE-754).
- **The first field of every stream is `t:u32`**: the timestamp in µs since boot.
- Field names use `[a-z0-9_]`.
- Derived fields carry their unit as a suffix (`alt_cm`, `p0_pa`). A sensor's raw fields carry no suffix, or `_raw`;
  their unit is defined by the model's converter.
- The payload's size is the sum of its fields' sizes. There is no padding between fields.

### 4.2 Mounting orientation (`mount`)

Three signed axes that say, for each body axis (x, y, z), which sensor axis matches it. `"+X+Y+Z"` is the identity;
`"+Z-Y+X"` means x_body = +Z_sensor, y_body = −Y_sensor and z_body = +X_sensor. The combination has to form a
right-handed triad.

Body frame: **z along the longitudinal axis, toward the nose**. x and y complete the right-handed triad. With the rocket
on the rail, z matches the world's vertical and points up ([ADR 0007](../docs/adr/0007-body-z-axis-toward-the-nose.md)).

The raw data is stored **in the sensor frame**. The rotation is applied when converting.

## 5. Records

```
+------+-----------+---------------------------+-------+
| 0xA5 | stream_id |  payload (per fields)     | crc8  |
+------+-----------+---------------------------+-------+
  1 B      1 B            N bytes                 1 B
```

- `0xA5` is the sync byte.
- `crc8` is computed over `stream_id` + `payload`, without the `0xA5`.
- **CRC-8/SMBUS**: polynomial `0x07`, initial value `0x00`, no reflection and no final XOR. Check value:
  `crc8("123456789") = 0xF4`.
- There is no length field: the size comes from the stream's descriptor.

### Example

The `imu0` stream with `t = 1 000 000 µs`, `az = 2048` (1 g at ±16 g), `gz = 164` (10 °/s at ±2000 °/s) and the rest at
0 is encoded like this (19 bytes):

```
a5 01 40 42 0f 00 00 00 00 00 00 08 00 00 00 00 a4 00 4e
│  │  └─ t ────┘ └ax─┘ └ay─┘ └az─┘ └gx─┘ └gy─┘ └gz─┘ └ crc8
│  └ stream_id
└ sync
```

## 6. Time

- `t` is the microcontroller's `micros()`: u32 in µs since boot.
- It wraps around every 2³² µs (about 71.6 minutes). A long wait on the rail can cross that limit. The reader
  **unwraps** the time of each stream: if `t` drops by more than 2³¹ from the previous record, it adds 2³².
- Each record carries its own `t`. No fixed rate is assumed: gaps are visible.

## 7. Reader rules

1. Check the magic and `format_version`. If the version is higher than the known one, reject the file with a clear
   message. If it is lower, try to read it and warn visibly (section 8).
2. Parse the JSON up to the first `'\0'` and ignore the padding.
3. For each record: read the sync byte and the `stream_id`, take N bytes per the descriptor and check the CRC.
4. **Resynchronization:** if the byte is not `0xA5`, if the `stream_id` is unknown or if the CRC fails, move forward
   1 byte from the start of the attempt and look for `0xA5` again. Count the dropped bytes and report them.
5. If the last record is incomplete (power cut), drop it without an error.
6. If a stream's model is unknown, deliver its raw columns. The same if it has no model.

A `0xA5` can show up inside a payload. When resynchronizing, a false positive requires the next byte to be a valid id
**and** the CRC to match, which is unlikely (≈ valid ids / 256 × 1/256).

## 8. Versioning and compatibility

- `format_version` changes **only if the container changes**: preamble, framing, CRC or types.
- Adding streams, fields to a stream or keys to the JSON does **not** change the version, because the file describes
  itself.
- A decoder reads only its own version safely. An earlier version is read with the current rules, with a warning, and
  the result is not guaranteed: a change in meaning can pass the CRC and give wrong values. If it cannot be read, the
  error names both versions. For an exact reading, use the decoder from that version's commit
  ([ADR 0009](../docs/adr/0009-older-log-versions-with-a-warning.md)).
- Each format change updates this spec and the fixtures in the same commit.

## 9. Stage 1 streams

| id | stream | contents | payload | record | nominal rate |
|---|---|---|---|---|---|
| 1 | `imu0` | MPU6050 ±16 g / ±2000 °/s: t + 6×i16 raw | 16 B | 19 B | 100 Hz |
| 2 | `baro0` | BMP280: t + `p_raw` u32 + `t_raw` u32 | 12 B | 15 B | 25 Hz |
| 3 | `state` | t + `from` u8 + `to` u8 + `reason` u8 | 7 B | 10 B | per event |
| 4 | `status` | t + `alt_cm` i32 + `flags` u8 | 9 B | 12 B | 10 Hz |
| 5 | `calib` | t + gyroscope bias (3×i16 raw) + `p0_pa` u32 | 14 B | 17 B | once per arming |

Data rate at the full rate: 19×100 + 15×25 + 12×10 ≈ **2.4 KB/s**, about **8.6 MB per hour**. Each model's conversion
is in [sensors/mpu6050.md](sensors/mpu6050.md) and [sensors/bmp280.md](sensors/bmp280.md).

## 10. Files on the SD card

- 8.3 names: `CGS00001.BIN`, `CGS00002.BIN`… At boot the first free number is used.
- The file is opened at power-on and the header is written in full before the first record.
- `sync()` about every 1 s and on each state transition. A power cut loses at most the last second.
- Over the serial port (`SerialLogSink`, for the bench) the bytes are the same, but there is no file and
  `session.boot` is 0.

## 11. Implementation notes in the firmware

- The JSON is written **minified** (no spaces). The example in section 3 takes 1597 bytes, so `header_size = 2048`.
- The JSON is first built in a fixed-size buffer, so `header_size` is known before writing and there is no need to go
  back in the file.
- `LogWriter` writes the container and does not know which sensors there are. `FlightLog` declares the stage 1 streams.
- Each record is handed to `ILogSink` in a single write.
- Payloads as packed `struct`s, with `static_assert(sizeof(...) == N)` against the size their `fields` declare.
- Bitwise CRC-8, without a table: it is simpler and the cost is negligible at these rates.

## References

- ArduPilot DataFlash logs: `FMT` messages that describe the rest. The same idea of a self-describing log.
- PX4 ULog: a definitions section and a data section.
