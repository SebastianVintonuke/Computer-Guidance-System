# 0004 — Compilar y cargar con PlatformIO por línea de comandos y Make

- Estado: Aceptado (probado en el Pico 2: compila, carga sin tocar BOOTSEL y se ve por serie)
- Fecha: 2026-10-31

## Contexto

Hay que compilar y cargar firmware en varias placas (Pi Pico 2 con RP2350 y más adelante, quizás, ESP32)
con un flujo parecido al de cualquier proyecto de software: archivos de texto versionados, dependencias
fijadas y comandos de terminal, sin depender de un IDE gráfico por fabricante.

## Decisión

- **PlatformIO Core (CLI)** como sistema de build: un `firmware/platformio.ini` con un env por placa. Descarga
  el compilador y las librerías de cada placa por proyecto.
- **`Makefile` en la raíz** como interfaz: `make build`, `make flash`, `make monitor`, con `BOARD=<env>`.
- **Plataformas fijadas** a una versión o a un commit, como en un lockfile.
- **RP2350:** la plataforma oficial de PlatformIO no incluye placas RP2350, así que se usa el fork
  `maxgerhardt/platform-raspberrypi` con el core `arduino-pico`, que es lo que documenta ese core.

Alternativas descartadas:

- **Arduino IDE / arduino-cli:** simple, pero sin env nativo para correr tests en la PC.
- **Un SDK por fabricante** (pico-sdk, ESP-IDF): más control, pero cada placa nueva trae otro sistema de build y
  se pierde la capa común de Arduino.
- **Zephyr:** buena abstracción de hardware, pero su curva de aprendizaje es alta para esta etapa.

## Consecuencias

- Un solo proyecto y los mismos comandos para todas las placas; VS Code es opcional.
- Se depende de un fork de terceros para RP2350. Se mitiga fijando el commit. Si el fork se abandona, la salida es
  `arduino-cli` o `pico-sdk` con CMake: `core` y `cgslog` no dependen de la herramienta de build.
- Cuando llegue el ESP32 hay que revisar de nuevo qué plataforma usar.
- Docker no se usa para cargar firmware, porque complica el acceso al USB. Sirve para compilar en CI.
