# Roadmap

## Etapa 1 — Formato de log y sistema inicial en el Pico 2

Hardware: la placa Argentum del equipo, con una Raspberry Pi Pico 2 (RP2350), una IMU MPU6500, un BMP280, una microSD y el
banco de capacitores que enciende los nicrom. Ver [hardware/](../hardware/README.md).

| Paso | Qué | Terminado cuando | Estado |
|---|---|---|---|
| 1.1 | Estructura del repo, documentación e infraestructura de build | `make dev` carga un hola mundo en el Pico 2 y se ve por la consola serie | Hecho |
| 1.2 | Env `native` en `platformio.ini`, modelos de sensor y máquina de estados en `core` | `pio test -e native` pasa con los vectores de [sensors/](../log-format/sensors/) y las secuencias de cada transición; `make build` compila | Hecho |
| 1.3 | `cgslog`: writer del header y los registros, más CRC | Un test nativo genera los fixtures de [log-format/fixtures/](../log-format/fixtures/) (`minimal`, `truncated`, `corrupt`) con su `.expected.json` | Hecho |
| 1.4 | Decoder TypeScript mínimo en `tools/`: `.BIN` → CSV por stream (crudo + SI) | Decodifica los tres fixtures igual que su `.expected.json` | Hecho |
| 1.5 | Drivers (MPU6050, BMP280, SD) y loop en `targets/pico2` | Escribe en la SD; duración del loop y uso de memoria medidos y anotados | Hecho |
| 1.6 | Pruebas de banco (ver abajo) | Logs de banco decodificados y revisados; umbrales de `flight_config` ajustados | Hecho en parte |
| 1.7 | Primer vuelo | El log del vuelo se decodifica completo y las transiciones tienen sentido | Hecho el 2026-11-22 |

**Avance:**

- **Firmware y log:** están todos los drivers, con el log en la microSD escrito desde el segundo núcleo
  ([ADR 0010](adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)). En una prueba de 30 minutos, el loop tardó como máximo
  0,54 ms.
- **Armado y disparo:** se arma con un plug "remove before flight", y los paracaídas se abren con nicrom encendidos desde el
  banco de capacitores.
- **Vuelo solo con la IMU:** el firmware puede volar sin el barómetro, con el apogeo por velocidad inercial
  ([sin barómetro](state-machine.md#sin-barómetro)). Así voló, porque el módulo del BMP280 dejaba el bus I2C en 0.
- **Fuera de lo previsto:** también están la [simulación de un vuelo](../firmware/README.md#simular-un-vuelo) y un primer
  [visor](../viewer/README.md), que es de la etapa 3.

**Primer vuelo (1.7):** el log se decodificó completo y las transiciones tienen sentido. El firmware detectó el despegue y el
apogeo, y dio las dos órdenes de disparo. Pero ningún paracaídas abrió, y el log mostró problemas del firmware y del cableado.
Ver el [informe y la lista de pendientes](vuelos/README.md#2026-11-22-primer-vuelo).

### Antes del próximo vuelo

1. **No armar con la IMU fallando:** la calibración tiene que pedir muestras durante todo `calib_ms`, y el autodiagnóstico
   tiene que fallar si la IMU deja de responder.
2. **Asegurar el cableado de la IMU,** que se cortó cuatro veces en la rampa.
3. **Guardar en el log la tensión del banco, la de VSYS y los pulsos de disparo,** para saber si cada nicrom recibió corriente.
4. **Revisar el canal 2** (GP21, el del main).
5. **Corregir el desborde de `micros()` en `cgs decode`,** para logs de más de 71 min.

### Pruebas de banco (1.6)

| Prueba | Para qué | Estado |
|---|---|---|
| Quieto 10 minutos | Ruido y deriva del bias del IMU, ruido de la altura barométrica | Hecho en parte: el ruido del giróscopo en reposo llegó a 0,73 °/s |
| Sacudidas y golpes | Que no haya despegues falsos y que un tirón fuerte y sostenido sí dispare | Hecho: un tirón de 7 g con la mano subió unos 2 m, lejos de [confirmar un vuelo](state-machine.md#confirmación-del-vuelo) |
| Escaleras o ascensor | Altura barométrica real contra medida; "apogeo" al empezar a bajar | Sin registro |
| Corte de energía a mitad de un log | El archivo sigue siendo legible hasta el último `sync()` | Sin registro |
| Latencia de la SD | Buscar huecos en `t` con distintas tarjetas | Hecho con una tarjeta: se trabó hasta 128 ms, sin huecos en la IMU |
| Disparo de los nicrom | Que el banco cargue y encienda cada nicrom | Hecho, con el [ensayo en el banco](state-machine.md#ensayo-en-el-banco) |

## Etapas futuras

- **2 — Simulador de replay:** target `replay` (env `native`) que lee un `.BIN` y lo pasa por el core actual. Sirve
  para comparar decisiones a bordo con las recalculadas y para probar parámetros y algoritmos.
- **3 — Visor web 2D/3D:** TypeScript, Svelte y Three.js, sobre el decoder de `tools/`. Iniciado en [viewer/](../viewer/):
  abre un log, lo reconstruye en 3D y lo reproduce. Faltan los gráficos 2D.
- **4 — Mejor estimación y más hardware:** tasas más altas y estimadores (Kalman para altura y velocidad, filtro
  de actitud), ya viables en el Pico 2. ESP32 como nuevo target si hace falta WiFi o Bluetooth.
- **5 — Telemetría, GPS, cámaras y control en vuelo.** El control en vuelo requiere simular a lazo cerrado
  (física + core).
