# Arquitectura

Objetivo: que la lógica de vuelo **no dependa del hardware**. El mismo código tiene que correr en la Pi Pico 2,
en otra placa como un ESP32, en los tests de la PC y, más adelante, en un simulador que reproduce vuelos
desde un log.

## Capas del firmware

```mermaid
flowchart LR
    subgraph HW["Hardware (solo en targets reales)"]
        MPU[MPU6500 / MPU6050]
        BMP[BMP280]
        SD[microSD]
        CON[Consola USB]
        SW[Plug de armado / zumbador / LED]
        BANK[Banco de capacitores / nicrom]
    end

    subgraph DRV["drivers/ — I/O, depende de Arduino"]
        DMPU[mpu6050]
        DBMP[bmp280]
        DSD["sd_log_sink (en targets/pico2)"]
        DCON[serial_log_sink]
        DARM[gpio_plug_arm_input]
        DBANK["capacitor_bank + bank_parachute_output"]
    end

    subgraph PORTS["ports/ — interfaces"]
        IMainController
        IImu
        IBarometer
        ILogSink
        IArmInput
        IParachuteOutput
        IIndicator
    end

    subgraph CORE["core/ — puro, sin Arduino"]
        MODEL["sensors/: modelos crudo → SI"]
        FSM["flight/: máquina de estados, altura barométrica e inercial"]
        FIRE["firing/: secuencia de disparo del banco"]
    end

    LOG["cgslog/ — writer del formato"]
    TGT["targets/pico2 — main.cpp"]

    MPU --- DMPU
    BMP --- DBMP
    SD --- DSD
    CON --- DCON
    SW --- DARM
    BANK --- DBANK
    DMPU -. implementa .-> IImu
    DBMP -. implementa .-> IBarometer
    DSD -. implementa .-> ILogSink
    DCON -. implementa .-> ILogSink
    DARM -. implementa .-> IArmInput
    DBANK -. implementa .-> IParachuteOutput
    DBANK --> FIRE
    TGT -. implementa .-> IMainController
    TGT --> PORTS
    TGT --> CORE
    TGT --> LOG
    LOG --> ILogSink
    MODEL --> FSM
```

| Carpeta | Qué contiene | Puede depender de |
|---|---|---|
| `firmware/lib/core/` | **Modelos de sensor** (crudo → SI, puros), **lógica de vuelo** (máquina de estados, altura barométrica e inercial, detectores) y **secuencia de disparo** del banco | nada: solo `<stdint.h>` y `<math.h>` |
| `firmware/lib/ports/` | Interfaces: `IMainController`, `IImu`, `IBarometer`, `ILogSink`, `IArmInput`, `IParachuteOutput`, `IIndicator` | `core` (tipos de muestra) |
| `firmware/lib/cgslog/` | Writer del [formato de log](../log-format/SPEC.md): header, registros, CRC. `FlightLog` declara los streams de la etapa 1 | `ports` (`ILogSink`), `core` (tipos y configuración) |
| `firmware/lib/drivers/` | Adaptadores reales: hablan I2C/SPI y entregan datos crudos, leen el plug de armado, cargan el banco y encienden los nicrom | `ports`, `core`, Arduino, Wire, SdFat |
| `firmware/targets/<placa>/` | Composition root: su implementación de `IMainController` crea los drivers, los conecta y corre el loop | todo |
| `shared/` | [Constantes](../shared/constants.jsonc) compartidas, de donde se generan las copias para C++ y TypeScript | nada |
| `firmware/test/` | Tests nativos de `core` y `cgslog`, con fakes de los puertos | `core`, `cgslog`, `ports` |

**Regla de oro:** `core`, `ports` y `cgslog` nunca incluyen `Arduino.h`. Por eso compilan en el env `native`
de PlatformIO y se testean en la PC. Si alguno deja de compilar en `native`, es que se metió una dependencia
de hardware.

## Driver vs. modelo de sensor

Cada sensor se divide en dos partes:

- **Driver** (`drivers/`): solo I/O. Configura el chip, lee los registros y entrega **cuentas crudas**. También
  expone lo que el header del log necesita declarar: dirección, configuración y calibración de fábrica.
- **Modelo** (`core/sensors/`): funciones puras que decodifican los bytes de los registros y convierten crudo → SI,
  a partir de la configuración y la calibración.

La máquina de estados solo recibe unidades SI y no sabe qué modelo de sensor hay. Esta división permite
reproducir vuelos: en un replay, los crudos salen del log en lugar del driver, y la conversión y la lógica son
exactamente las mismas que en vuelo.

## El loop en el Pico 2 (pseudocódigo)

```
setup:
  logSink.begin(): abre CGSnnnnn.BIN
  escribir el header: descriptor de cada driver + streams del core + flight_config

loop (agenda por micros()):
  t = clock.micros()
  si toca IMU:   raw = imu.read();  log(imu0, t, raw);  fsm.onImu(t, mpu6050::toSi(raw, cfg, bias))
  si toca baro:  raw = baro.read(); log(baro0, t, raw); fsm.onBaro(t, bmp280::toSi(raw, calib))
  out = fsm.update(t, armInput.closed(), autodiagnosticoOk)
  si out.calibrated: bias = mpu6050::gyroBiasFromSi(...); log(calib, ...)
  si out.transition: log(state, ...); sync(); si vuelve a POWERED_ON: bias = 0
  si out.prepare_outputs: drogue.prepare(); main.prepare()   // carga el banco
  si out.deploy_drogue: drogue.deploy()
  si out.deploy_main:   main.deploy()
  si llega a WAITING:   drogue.finish(); main.finish()      // deja de cargar
  drogue.update(); main.update()                              // avanza la secuencia de disparo
  si toca status:    log(status, t, out.alt_cm, flags)
  indicator.show(out.state)
```

La lógica de vuelo no hace I/O: recibe datos y devuelve decisiones. El target es el que lee, loguea y actúa.

## Convenciones

- **Unidades SI** dentro del core: m, s, m/s², rad/s y Pa. El tiempo entra como `uint32_t` en µs; el core
  nunca llama a `millis()` ni a `micros()`.
- **Solo `float`, nunca `double`.** El Cortex-M33 del RP2350 tiene FPU de precisión simple, así que `float` es lo
  rápido. Usarlo en todos lados también hace comparables los resultados de la placa y del replay en la PC.
- **Sin memoria dinámica** (`new`/`malloc`), **sin excepciones** y sin RTTI en el core. Buffers de tamaño fijo. No
  es por falta de RAM: es para que el vuelo no pueda fallar por quedarse sin memoria a mitad de camino.
- **Interfaces con métodos virtuales:** su costo es despreciable en esta placa.
- **Marcos de referencia:** los crudos se guardan en el marco del sensor. La orientación de montaje (`mount`,
  definida en el target) se aplica al convertir. El marco del cuerpo tiene z a lo largo del eje del cohete,
  hacia la nariz, de modo que en la rampa coincide con la vertical del mundo ([ADR 0007](adr/0007-eje-z-del-cuerpo-hacia-la-nariz.md)).
- **Idioma:** documentación en español; identificadores, comentarios de código y mensajes de commit en inglés.
- **Mensajes de commit:** `tipo(alcance): resumen`, con el resumen en imperativo y sin punto final, por ejemplo
  `feat(firmware): add flight core and ports`.
  - **Tipos:** `feat`, `fix`, `docs`, `test`, `refactor`, `build` y `chore`.
  - **Alcances:** `firmware`, `tools`, `viewer`, `log-format` y `hardware`. Se omite si el cambio afecta a todo el repo.

## Cómo agregar un sensor

1. Driver en `firmware/lib/drivers/<modelo>_driver`: solo I/O, entrega crudos y expone su configuración y su
   calibración.
2. Modelo puro en `firmware/lib/core/sensors/<modelo>_model`: crudo → SI, con tests nativos.
3. `log-format/sensors/<modelo>.md`: campos, configuración, conversión y vectores de prueba.
4. Convertidor TypeScript en `tools/`, validado con los mismos vectores.
5. Declararlo en `firmware/lib/cgslog/flight_log` como un stream nuevo, con un `id` libre, y conectarlo en el target.

[SPEC.md](../log-format/SPEC.md) y el decoder genérico **no cambian**.

## Cómo agregar una constante

Según [ADR 0008](adr/0008-una-sola-fuente-para-las-constantes.md):

1. Si cambia con la configuración de vuelo o la comparten el firmware y el decoder, va en
   [constants.jsonc](../shared/constants.jsonc). Compilar el firmware regenera sus copias.
2. Si la usa un único archivo, va en ese archivo, con nombre. Si la comparten varios archivos de un sistema, en un `.h`: por
   ejemplo, los pines en `targets/<placa>/board_pins.h`.
3. Si viene de una hoja de datos, va con el driver de su sensor, salvo que también la necesite el decoder.
4. En la documentación se menciona por su nombre. Los tests conservan sus propios valores.

## Cómo agregar una placa

1. Crear `firmware/targets/<placa>/` con su `main.cpp`, sus pines y su implementación de `IMainController`.
2. Agregar el env correspondiente en `platformio.ini`.
3. Reutilizar los drivers si la placa usa el core de Arduino (ESP32 lo tiene). Si no, escribir drivers
   nuevos para los mismos puertos.

`core`, `cgslog` y el formato de log no cambian.

## Cómo agregar un almacenamiento

1. Implementar `ILogSink` en `firmware/lib/drivers/`, o en el target si depende de librerías de esa placa, como
   `SdLogSink` en `targets/pico2/`.
2. Enchufarlo en el `main.cpp` del target.

El controlador, `cgslog`, `core` y el formato de log no cambian. Hoy están `SerialLogSink`, para el banco, y
`SdLogSink`, para la microSD ([ADR 0006](adr/0006-microsd-para-el-log-y-no-flash-interna.md)).

## Lo que este diseño deja abierto (etapas futuras)

- **Simulador de replay:** un target más (`targets/replay`, env `native`) cuyos "drivers" leen un `.BIN`.
  Alimenta los mismos modelos y la misma máquina de estados, y permite comparar lo que decidió el cohete con lo
  que decide el código actual o con otros parámetros. Es distinto de [`targets/sim`](../firmware/README.md#simular-un-vuelo),
  que ya existe e inventa un vuelo en lugar de reproducir uno real.
- **Dos núcleos:** ya se usan para el log en la SD ([ADR 0010](adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)). Para
  sumar otro trabajo al núcleo 1, vale la misma regla: cada periférico pertenece a un solo núcleo, y lo que cruza de uno al otro
  pasa por una cola que no bloquea.
- **Visor web 2D/3D:** consume el decoder de `tools/`. La matemática de vuelo con la que se decide queda en C++, y el visor
  solo dibuja. Como el log todavía no trae la orientación, [viewer/](../viewer/) la calcula integrando el giroscopio, solo para
  mostrarla. Cuando el firmware tenga un estimador (etapa 4), debería registrarla y el visor debería usar esa. Sin GPS, la
  vista 3D muestra actitud y altura, pero no la deriva horizontal.
- **Telemetría:** el mismo framing de registros (sync + id + payload + CRC) sirve para un enlace de radio.
