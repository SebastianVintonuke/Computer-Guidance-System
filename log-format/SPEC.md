# Formato de log CGS — especificación v1

Estado: **borrador** (etapa 1). Fuente de verdad del formato. El writer del firmware
(`firmware/lib/cgslog/`) y el decoder de las herramientas (`tools/`) implementan este documento y se validan
contra los archivos de [fixtures/](fixtures/).

## 1. Principios

1. **Autodescriptivo.** El archivo explica su propio contenido. Un decoder que nunca vio un sensor igual puede
   leer sus registros.
2. **Datos crudos.** Se guardan las cuentas tal como las entrega cada sensor, más todo lo necesario para
   convertirlas a unidades físicas. La conversión se hace a bordo (para decidir) y en la PC (para analizar),
   nunca "en el log".
3. **Contenedor y contenido separados.** Esta spec define solo el contenedor: header, registros y tipos. Qué
   sensores hay y qué campos tienen lo declara el firmware en el header. La forma de convertir cada modelo a SI
   está en [sensors/](sensors/).
4. **Header vs. registros.** El header contiene lo que se sabe al abrir el archivo (firmware, sensores,
   configuración, calibración de fábrica, umbrales). Lo que se descubre después va como registro: calibración
   en la rampa, transiciones de estado y estimaciones.

## 2. Estructura del archivo

```
offset          contenido
0               magic "CGSL" (4 bytes ASCII)
4               format_version  u16
6               header_size     u16   (bytes totales del header, múltiplo de 512)
8               JSON UTF-8 terminado en '\0', relleno con 0x00 hasta header_size
header_size     registros, uno detrás de otro, hasta el fin del archivo
```

- Todos los enteros multibyte son **little-endian**. RP2350 y ESP32 lo son nativamente.
- `header_size` es múltiplo de 512 para que los registros empiecen alineados a un sector de una SD. Si el JSON
  no entra en 512 bytes, se usan 1024, 1536, etc.
- `format_version` vale `1` para esta spec.

## 3. Header JSON

Objeto JSON con estas claves de primer nivel:

| Clave | Obligatoria | Contenido |
|---|---|---|
| `fw` | sí | `name`, `ver`, `git` (hash corto), `target` (por ejemplo `"pico2"`) |
| `session` | sí | `boot`: número de sesión, el mismo del archivo (`CGS00042.BIN` → 42). La placa no tiene un reloj con batería, así que no hay fecha. |
| `time` | sí | Base de tiempo de los registros: `field` (`"t"`), `unit` (`"us"`), `source` (`"micros"`), `bits` (`32`) |
| `streams` | sí | Lista de descriptores de stream (sección 4) |
| `enums` | no | Diccionario `nombre → [etiquetas]`; el índice es el valor numérico |
| `flight_config` | no | Umbrales y tiempos con los que corrió la máquina de estados ([state-machine.md](../docs/state-machine.md)) |

Los lectores **ignoran las claves desconocidas**. Esto permite agregar información sin romper nada.

### Ejemplo completo (etapa 1)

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

## 4. Descriptor de stream

Un *stream* es una secuencia de registros con la misma forma. Normalmente corresponde a un sensor o a un tipo
de dato que produce el firmware.

| Clave | Obligatoria | Contenido |
|---|---|---|
| `id` | sí | Entero 1–254, único en el archivo. Los valores 0 y 255 están reservados. |
| `name` | sí | Nombre único y legible: `imu0`, `baro0`, `state`… Si hay dos sensores iguales: `imu0`, `imu1`. |
| `fields` | sí | Lista de campos `nombre:tipo` separados por coma. Define el payload (sección 5). |
| `model` | no | Modelo del sensor (`MPU6050`, `BMP280`). Le indica al decoder qué convertidor usar. Si no tiene, es un stream propio del firmware. |
| `rate_hz` | no | Tasa nominal máxima. Es informativa: la tasa real se deduce de `t` y puede variar según el estado. |
| `config` | no | Configuración del sensor que hace falta para convertir los datos (rangos, filtros, dirección). Depende del modelo. |
| `calib` | no | Calibración de fábrica leída del sensor. Depende del modelo. |
| `mount` | no | Orientación de montaje (sección 4.2). |
| `enums` | no | Campo → nombre de un enum del primer nivel. |
| `bits` | no | Campo → lista de nombres de bits (bit 0 primero). |

### 4.1 Campos

- Tipos válidos: `u8 i8 u16 i16 u32 i32 f32` (1, 1, 2, 2, 4, 4 y 4 bytes; `f32` es IEEE-754).
- **El primer campo de todo stream es `t:u32`**: la marca de tiempo en µs desde el arranque.
- Los nombres de campo usan `[a-z0-9_]`.
- Los campos derivados llevan la unidad como sufijo (`alt_cm`, `p0_pa`). Los campos crudos de un sensor no
  llevan sufijo, o llevan `_raw`; su unidad la define el convertidor del modelo.
- El tamaño del payload es la suma de los tamaños de sus campos. No hay relleno entre campos.

### 4.2 Orientación de montaje (`mount`)

Son tres ejes con signo que indican, para cada eje del cuerpo (x, y, z), qué eje del sensor le corresponde.
`"+X+Y+Z"` es la identidad; `"+Z-Y+X"` significa x_cuerpo = +Z_sensor, y_cuerpo = −Y_sensor y
z_cuerpo = +X_sensor. La combinación tiene que formar una terna derecha.

Marco del cuerpo: **z a lo largo del eje longitudinal, hacia la nariz**. x e y completan la terna derecha. Con el cohete en
la rampa, z coincide con la vertical del mundo y apunta hacia arriba ([ADR 0007](../docs/adr/0007-eje-z-del-cuerpo-hacia-la-nariz.md)).

Los datos crudos se guardan **en el marco del sensor**. La rotación se aplica al convertir.

## 5. Registros

```
+------+-----------+---------------------------+-------+
| 0xA5 | stream_id |  payload (según fields)   | crc8  |
+------+-----------+---------------------------+-------+
  1 B      1 B            N bytes                 1 B
```

- `0xA5` es el byte de sincronismo.
- `crc8` se calcula sobre `stream_id` + `payload`, sin incluir el `0xA5`.
- **CRC-8/SMBUS**: polinomio `0x07`, valor inicial `0x00`, sin reflexión y sin XOR final. Valor de control:
  `crc8("123456789") = 0xF4`.
- No hay campo de longitud: el tamaño sale del descriptor del stream.

### Ejemplo

El stream `imu0` con `t = 1 000 000 µs`, `az = 2048` (1 g a ±16 g), `gz = 164` (10 °/s a ±2000 °/s) y el
resto en 0 se codifica así (19 bytes):

```
a5 01 40 42 0f 00 00 00 00 00 00 08 00 00 00 00 a4 00 4e
│  │  └─ t ────┘ └ax─┘ └ay─┘ └az─┘ └gx─┘ └gy─┘ └gz─┘ └ crc8
│  └ stream_id
└ sync
```

## 6. Tiempo

- `t` es `micros()` del microcontrolador: u32 en µs desde el arranque.
- Da la vuelta cada 2³² µs (unos 71,6 minutos). Una espera larga en la rampa puede cruzar ese límite. El lector
  **desenrolla** el tiempo de cada stream: si `t` baja más de 2³¹ respecto al registro anterior, suma 2³².
- Cada registro lleva su propia `t`. No se asume una tasa fija: los huecos son visibles.

## 7. Reglas del lector

1. Verificar el magic y `format_version`. Si la versión es mayor a la conocida, rechazar el archivo con un
   mensaje claro. Si es menor, intentar leerlo y advertirlo de forma visible (sección 8).
2. Parsear el JSON hasta el primer `'\0'` e ignorar el relleno.
3. Para cada registro: leer el byte de sync y el `stream_id`, tomar N bytes según el descriptor y verificar el
   CRC.
4. **Resincronización:** si el byte no es `0xA5`, si el `stream_id` es desconocido o si el CRC falla, avanzar
   1 byte desde el inicio del intento y volver a buscar `0xA5`. Contar los bytes descartados y reportarlos.
5. Si el último registro está incompleto (corte de energía), descartarlo sin error.
6. Si el modelo de un stream es desconocido, entregar sus columnas crudas. Lo mismo si no tiene modelo.

Un `0xA5` puede aparecer dentro de un payload. Al resincronizar, un falso positivo requiere que el byte
siguiente sea un id válido **y** que el CRC coincida, lo que es poco probable (≈ ids válidos / 256 × 1/256).

## 8. Versionado y compatibilidad

- `format_version` cambia **solo si cambia el contenedor**: preámbulo, framing, CRC o tipos.
- Agregar streams, campos a un stream o claves al JSON **no** cambia la versión, porque el archivo se describe
  a sí mismo.
- Un decoder lee con seguridad solo su versión. Una versión anterior se intenta leer con las reglas actuales, con una advertencia, y el
  resultado no está garantizado: un cambio de significado puede pasar el CRC y dar valores incorrectos. Si no se puede leer, el error
  nombra las dos versiones. Para una lectura exacta se usa el decoder del commit de esa versión ([ADR 0009](../docs/adr/0009-logs-de-versiones-viejas-con-advertencia.md)).
- Cada cambio de formato actualiza esta spec y los fixtures en el mismo commit.

## 9. Streams de la etapa 1

| id | stream | contenido | payload | registro | tasa nominal |
|---|---|---|---|---|---|
| 1 | `imu0` | MPU6050 ±16 g / ±2000 °/s: t + 6×i16 crudos | 16 B | 19 B | 100 Hz |
| 2 | `baro0` | BMP280: t + `p_raw` u32 + `t_raw` u32 | 12 B | 15 B | 25 Hz |
| 3 | `state` | t + `from` u8 + `to` u8 + `reason` u8 | 7 B | 10 B | por evento |
| 4 | `status` | t + `alt_cm` i32 + `flags` u8 | 9 B | 12 B | 10 Hz |
| 5 | `calib` | t + bias del giróscopo (3×i16 crudos) + `p0_pa` u32 | 14 B | 17 B | una vez por armado |

Tasa de datos a régimen completo: 19×100 + 15×25 + 12×10 ≈ **2,4 KB/s**, unos **8,6 MB por hora**. La
conversión de cada modelo está en [sensors/mpu6050.md](sensors/mpu6050.md) y
[sensors/bmp280.md](sensors/bmp280.md).

## 10. Archivos en la SD

- Nombre en formato 8.3: `CGS00001.BIN`, `CGS00002.BIN`… Al arrancar se usa el primer número libre.
- El archivo se abre al encender y el header se escribe completo antes del primer registro.
- `sync()` cada ~1 s y en cada transición de estado. Un corte de energía pierde como máximo el último segundo.
- Por el puerto serie (`SerialLogSink`, para el banco) los bytes son los mismos, pero no hay archivo y `session.boot`
  vale 0.

## 11. Notas de implementación en el firmware

- El JSON se escribe **minificado** (sin espacios). El ejemplo de la sección 3 ocupa 1597 bytes, así que
  `header_size = 2048`.
- El JSON se arma primero en un buffer de tamaño fijo, así `header_size` se conoce antes de escribir y no hace falta
  volver atrás en el archivo.
- `LogWriter` escribe el contenedor y no sabe qué sensores hay. `FlightLog` declara los streams de la etapa 1.
- Cada registro se entrega en una sola escritura a `ILogSink`.
- Payloads como `struct` empaquetadas, con `static_assert(sizeof(...) == N)` contra el tamaño que declaran sus
  `fields`.
- CRC-8 bit a bit, sin tabla: es más simple y el costo es despreciable a estas tasas.

## Referencias

- ArduPilot DataFlash logs: mensajes `FMT` que describen al resto. Es el mismo concepto de log autodescriptivo.
- PX4 ULog: sección de definiciones y sección de datos.
