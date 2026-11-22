# firmware

Firmware de vuelo en C++. Es un único proyecto de PlatformIO con un env por placa. Ver
[architecture.md](../docs/architecture.md) para las capas y sus reglas.

## Estructura

```
firmware/
├── lib/
│   ├── core/      # PURO: modelos de sensor (crudo → SI), máquina de estados, altura barométrica e inercial, secuencia de disparo
│   ├── ports/     # interfaces: IMainController, IImu, IBarometer, ILogSink, IArmInput, IParachuteOutput, IIndicator
│   ├── cgslog/    # writer del formato de log (../log-format/SPEC.md)
│   ├── logqueue/  # PURO: cola de bytes entre núcleos y QueuedLogSink, que escribe la SD desde el núcleo 1
│   └── drivers/   # adaptadores reales: mpu6050, bmp280, interruptor o plug de armado, banco de capacitores y sus nicrom, zumbador y LED, log por consola — dependen de Arduino
├── targets/
│   ├── pico2/     # main.cpp y Pico2MainController: crea drivers, los conecta al core y corre el loop.
│   │              # También SdLogSink, que usa SdFat y SPI de arduino-pico
│   └── sim/       # vuelo simulado en la PC: Arduino, bus I2C y sensores falsos, y un modelo del vuelo
└── test/          # tests nativos (Unity) de core y cgslog, con la misma estructura que lib/
```

`targets/` no se llama `boards/` porque PlatformIO reserva `boards/` para manifiestos de placas
personalizadas.

## Envs

| Env | Plataforma | Para qué |
|---|---|---|
| `pico2` | fork `maxgerhardt/platform-raspberrypi`, placa `rpipico2`, core `arduino-pico` | Pi Pico 2 (RP2350), con el log por consola; env por defecto |
| `pico2-sd` | igual que `pico2` | la misma placa, con el log en la microSD: `make flash BOARD=pico2-sd` |
| `pico2-sd-imu` | igual que `pico2` | como `pico2-sd`, pero vuela solo con la IMU, sin barómetro ([sin barómetro](../docs/state-machine.md#sin-barómetro)): `make flash BOARD=pico2-sd-imu` |
| `pico2-vuelo` | igual que `pico2` | **la versión de vuelo**: `pico2-sd-imu` con su propio nombre en el log: `make flash BOARD=pico2-vuelo` |
| `pico2-sd-ensayo` | igual que `pico2` | **ensayo en el banco, nunca para volar**: un tirón con la mano es el despegue, el banco carga a los 18 s, el nicrom 1 se enciende a los 20 s y el 2, 2 s después ([ensayo](../docs/state-machine.md#ensayo-en-el-banco)): `make flash BOARD=pico2-sd-ensayo` |
| `native` | `native` | tests del código puro en la PC, sin hardware: `make test` |
| `sim` | `native` | vuelo simulado en la PC, con el controlador y los drivers reales: `make sim` |
| `sim-imu` | `native` | el mismo vuelo simulado, solo con la IMU: `pio run -d firmware -e sim-imu` y después `firmware/.pio/build/sim-imu/program \| cgs decode -` |

Los comandos se corren desde la raíz del repo. Por qué esta herramienta: [ADR 0004](../docs/adr/0004-compilar-y-cargar-con-platformio-cli-y-make.md).

```bash
make build                # compila para la placa por defecto (pico2)
make flash                # compila y carga
make monitor              # muestra el log de la placa, decodificado
make dev                  # carga y muestra el log
make sim                  # simula un vuelo en la PC y muestra su log
make size                 # uso de RAM y flash
make test                 # tests del firmware, del decoder y del visor, sin hardware
make flash BOARD=<env>    # lo mismo para otra placa
```

## Tests

Cada archivo de `lib/` tiene su análogo en `test/`, en la misma ruta y con su propia clase:

| Código | Test | Clase |
|---|---|---|
| `lib/core/sensors/bmp280_model.cpp` | `test/core/sensors/test_bmp280_model/test_bmp280_model.cpp` | `TestBmp280Model` |

- PlatformIO solo reconoce como suite una carpeta con prefijo `test_` y compila cada suite como un programa
  aparte. Por eso cada archivo de test va en su propia carpeta y tiene su propio `main`.
- `test/cgslog/test_fixtures` regenera los archivos de `log-format/fixtures/` en cada `make test`.
- Los tests son métodos `static` de la clase, porque `RUN_TEST` de Unity recibe punteros a función. `run()` los
  ejecuta todos.

## Ver el log

Con `SerialLogSink`, el puerto USB lleva solo los bytes del log, y `make monitor` los muestra como texto con el
[decoder](../tools/README.md). El firmware no imprime nada más: todo lo que importa está en el log.

La placa espera hasta 30 s a que se abra el puerto, para no perder el header. Si no se abre a tiempo, el log queda cerrado
y no se puede armar: hay que reiniciar la placa con `make monitor` corriendo. A tasa completa son unas 135 líneas por
segundo, así que para mirar algo puntual conviene [filtrar con un pipe](../tools/README.md#ver-una-placa-en-vivo).

Con `make flash BOARD=pico2-sd`, el log va a la microSD. Cada arranque crea el primer nombre libre desde `CGS00001.BIN`,
y si no puede abrir la tarjeta, el autodiagnóstico falla y no se puede armar. Para leerlo, desconectar el USB, sacar la
tarjeta y decodificar el archivo en la PC con `cgs decode`.

## Simular un vuelo

`make sim` corre un vuelo completo en la PC, en menos de un segundo, y muestra su log con el decoder:

```bash
make sim | grep -E ' (state|calib) '                        # solo los eventos
make sim SEED=7                                             # otro ruido de los sensores
firmware/.pio/build/sim/program > vuelo.BIN                 # guarda el log, para decodificarlo después
firmware/.pio/build/sim/program | cgs decode - --out vuelo/ # un CSV por stream
```

Corre el mismo `Pico2MainController`, los mismos drivers, la misma máquina de estados y el mismo `cgslog` que la placa. Lo
único falso es lo que está debajo de los drivers: la API de Arduino, el bus I2C y los registros de los sensores. El tiempo
es virtual, así que el resultado es siempre el mismo para una misma semilla. El log dice `"target":"sim"` en su header, para
no confundirlo con un vuelo real.

| Momento | Qué pasa |
|---|---|
| 0 s | Encendido, con el interruptor abierto |
| 5 s | Se cierra el interruptor de armado |
| 15 s | Se enciende el motor: el H68, con su curva de empuje, durante 2,6 s |
| unos 22,8 s | Apogeo, a unos 210 m |
| unos 23,5 s | El firmware detecta el apogeo y ordena abrir el paracaídas de estabilización. Baja a unos 13 m/s |
| unos 28,3 s | A unos 150 m, ordena abrir el principal. Baja a unos 7,8 m/s |
| unos 47 s | Aterriza y queda acostado. La simulación termina 20 s después |

El cohete es el final, del modelo de OpenRocket del equipo (Modelo LASC v1): motor H68, 2,285 kg al despegar, 180 g de propelente
y los coeficientes de arrastre del cuerpo y de cada paracaídas. En OpenRocket llega a 211 m a los 7,85 s, y acá a 209,6 m a los
7,78 s.

Los paracaídas se abren solo si el firmware lo ordena, a través de `IParachuteOutput`: sin la orden, el cohete cae sin frenar. Al
final, por stderr, sale lo que pasó realmente en el modelo, para compararlo con lo que detectó el firmware. Un test de
`make test` hace esa comparación ([sim.test.ts](../tools/test/sim.test.ts)).

**Qué no demuestra:** el vuelo es vertical, y la vibración del motor es inventada. No modela el filtro del barómetro ni picos de presión,
ni los tiempos reales del bus o de escribir el log, y no reemplaza las pruebas en la placa con los sensores reales.

## Reglas

- `core`, `ports` y `cgslog` **no incluyen `Arduino.h`** y tienen que compilar en `native`.
- Sin `new`/`malloc` ni excepciones en el core. Solo `float`, nunca `double`.
- **Constantes:** con nombre, y las compartidas en [constants.jsonc](../shared/constants.jsonc) ([ADR 0008](../docs/adr/0008-una-sola-fuente-para-las-constantes.md)).
  `lib/core/generated_constants.h` se genera en cada compilación.
- El tiempo se inyecta (`uint32_t` en µs). El core no llama a `millis()`/`micros()`.
- **Log:** `main.cpp` elige la implementación de `ILogSink` ([ADR 0006](../docs/adr/0006-microsd-para-el-log-y-no-flash-interna.md)). El env `pico2` usa
  `SerialLogSink`, para el banco, y `pico2-sd` usa `SdLogSink`, con la librería SdFat que ya incluye `arduino-pico`, detrás de un `QueuedLogSink`
  para escribir desde el núcleo 1 ([ADR 0010](../docs/adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)).
- **Sensores:** los drivers del MPU6050 y del BMP280 son propios y mínimos, porque hacen falta los datos crudos y la calibración, que las librerías genéricas suelen esconder.
