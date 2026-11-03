# Roadmap

## Etapa 1 — Formato de log y sistema inicial en el Pico 2

Hardware: Raspberry Pi Pico 2 (RP2350) + MPU6050 + BMP280 + módulo microSD. Hasta que esté la SD, el log se ve por la consola ([ADR 0006](adr/0006-microsd-para-el-log-y-no-flash-interna.md)). Ver [hardware/](../hardware/README.md).

| Paso | Qué | Terminado cuando |
|---|---|---|
| 1.1 | Estructura del repo, documentación e infraestructura de build | `make dev` carga un hola mundo en el Pico 2 y se ve por la consola serie |
| 1.2 | Env `native` en `platformio.ini`, modelos de sensor y máquina de estados en `core` | `pio test -e native` pasa con los vectores de [sensors/](../log-format/sensors/) y las secuencias de cada transición; `make build` compila |
| 1.3 | `cgslog`: writer del header y los registros, más CRC | Un test nativo genera los fixtures de [log-format/fixtures/](../log-format/fixtures/) (`minimal`, `truncated`, `corrupt`) con su `.expected.json` |
| 1.4 | Decoder TypeScript mínimo en `tools/`: `.BIN` → CSV por stream (crudo + SI) | Decodifica los tres fixtures igual que su `.expected.json` |
| 1.5 | Drivers (MPU6050, BMP280, SD) y loop en `targets/pico2` | Escribe en la SD; duración del loop y uso de memoria medidos y anotados |
| 1.6 | Pruebas de banco (ver abajo) | Logs de banco decodificados y revisados; umbrales de `flight_config` ajustados |
| 1.7 | Primer vuelo | El log del vuelo se decodifica completo y las transiciones tienen sentido |

**Avance:** ya están el env `native`, los modelos del MPU6050 y el BMP280 y la máquina de estados (1.2), `cgslog` y
sus fixtures (1.3), el decoder (1.4), y los drivers de los sensores, del interruptor de armado, del zumbador, de los LED de los
paracaídas y del log por consola, con el controlador que los conecta (parte de 1.5). Todo eso ya funcionó en la placa. El
driver de SD también grabó en la placa un log de banco completo, con el módulo de 3,3 V, escribiendo desde el segundo núcleo
([ADR 0010](adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)). En una prueba de 30 minutos, el loop tardó como máximo 0,54 ms. También están la [simulación de un vuelo](../firmware/README.md#simular-un-vuelo),
que no estaba prevista en esta etapa, y un primer [visor](../viewer/README.md), de la etapa 3.

### Pruebas de banco (1.6)

1. **Quieto 10 minutos:** ruido y deriva del bias del IMU, ruido de la altura barométrica.
2. **Sacudidas y golpes:** que no haya despegues falsos y que un tirón fuerte y sostenido sí dispare.
3. **Escaleras o ascensor:** altura barométrica real contra medida; "apogeo" al empezar a bajar.
4. **Corte de energía a mitad de un log:** el archivo sigue siendo legible hasta el último `sync()`.
5. **Latencia de la SD:** buscar huecos en `t` con distintas tarjetas.

## Etapas futuras

- **2 — Simulador de replay:** target `replay` (env `native`) que lee un `.BIN` y lo pasa por el core actual. Sirve
  para comparar decisiones a bordo con las recalculadas y para probar parámetros y algoritmos.
- **3 — Visor web 2D/3D:** TypeScript, Svelte y Three.js, sobre el decoder de `tools/`. Iniciado en [viewer/](../viewer/):
  abre un log, lo reconstruye en 3D y lo reproduce. Faltan los gráficos 2D.
- **4 — Mejor estimación y más hardware:** tasas más altas y estimadores (Kalman para altura y velocidad, filtro
  de actitud), ya viables en el Pico 2. ESP32 como nuevo target si hace falta WiFi o Bluetooth.
- **5 — Telemetría, GPS, cámaras y control en vuelo.** El control en vuelo requiere simular a lazo cerrado
  (física + core).
