# 0005 — La Pi Pico 2 reemplaza al Arduino Nano como primera placa

- Estado: Aceptado
- Fecha: 2026-10-31

## Contexto

La etapa 1 estaba pensada para un Arduino Nano (2 KB de RAM, 5 V). La primera placa disponible es una Raspberry Pi
Pico 2 H (RP2350: 520 KB de RAM, 4 MB de flash, 150 MHz, 3,3 V). El Nano se abandona, no queda como target
secundario.

## Decisión

El Pico 2 es la placa de la etapa 1 (`firmware/targets/pico2`, env `pico2`). Las restricciones que existían solo por
el Nano se eliminan de los docs: textos en `PROGMEM`, presupuesto de RAM y compensación de presión de 32 bits.

Se mantiene lo que sigue teniendo sentido por otras razones:

- **Solo `float` en el core:** el FPU es de precisión simple.
- **Sin memoria dinámica en el core:** ahora la razón es la fiabilidad en vuelo.
- **Formato de log (ADR 0003):** sin cambios. CSV ya sería posible, pero el binario sigue siendo más compacto,
  detecta corrupción y no pierde datos.
- **C++ con PlatformIO (ADR 0002):** sin cambios. El Nano era el motivo principal para descartar Rust y parte del
  motivo para descartar MicroPython, pero siguen valiendo el core reutilizable en la PC y que ya funciona.

## Consecuencias

- **La electrónica pasa a 3,3 V.** Cambian los módulos y las conexiones: ver [hardware/](../../hardware/README.md).
- Hay margen para mejoras que antes no entraban: buffer en RAM para absorber la latencia de la SD, usar el segundo
  núcleo para escribir, tasas de muestreo más altas y estimadores más caros.
- Los ADR 0002 y 0003 mencionan al Nano como contexto histórico y no se editan.
