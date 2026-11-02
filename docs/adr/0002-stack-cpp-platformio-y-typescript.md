# 0002 — Firmware en C++/PlatformIO, herramientas en TypeScript

- Estado: Aceptado
- Fecha: 2026-10-30

## Contexto

El hardware va a cambiar: Arduino Nano (AVR), después Pi Pico (RP2040) y ESP32. La lógica de vuelo tiene que
compilar para todas esas placas y también para la PC, para testearla y reproducir vuelos. Las herramientas de
PC (decodificar logs y, más adelante, el visor web 3D) corren en Node y en el navegador.

## Decisión

- **Firmware:** C++ con PlatformIO. Un solo proyecto con un env por placa, más un env `native` para tests y
  simulación.
- **Herramientas y visor:** TypeScript.

Alternativas descartadas:

- **Rust (embassy / embedded-hal):** buena abstracción de hardware, pero el soporte para AVR (el Nano) es
  experimental.
- **MicroPython:** no corre en el Nano, es lento para loops de 100 Hz y el core no se puede reutilizar en la PC.
- **Python para las herramientas:** bueno para análisis numérico, pero obligaría a reescribir el decoder en TS
  para el visor web.

## Consecuencias

- PlatformIO compila para AVR, RP2040 y ESP32 desde el mismo proyecto, y su env `native` permite testear el
  core sin hardware.
- El decoder TypeScript se comparte entre la CLI y el visor web.
- **Las conversiones de sensores quedan duplicadas** (C++ a bordo, TS en la PC). Se mitiga con vectores de
  prueba compartidos en [log-format/sensors/](../../log-format/sensors/). Más adelante se puede compilar el
  core a WebAssembly para no duplicar.
