# 0003 — Log binario autodescriptivo con datos crudos

- Estado: Aceptado
- Fecha: 2026-10-30

## Contexto

El log de vuelo es la base de todo lo demás: análisis, replay en un simulador y visualización 3D. Tiene que
escribirse desde un Arduino Nano (2 KB de RAM, 32 KB de flash) a unos 100 Hz en una microSD. Además, tiene que
seguir sirviendo cuando cambien o se agreguen sensores, y cuando mejoren los algoritmos de conversión y
estimación.

## Decisión

Se adopta el formato descripto en [SPEC.md](../../log-format/SPEC.md):

1. **Header JSON + registros binarios.** El header describe cada stream: modelo, campos tipados, configuración
   y calibración. Cada registro es `0xA5 | id | payload | crc8`.
2. **Datos crudos:** cuentas del ADC tal como salen del sensor, con todo lo necesario para convertirlas en el
   header.
3. **Además, las decisiones:** se registran las transiciones de estado, la altura calculada a bordo y la
   calibración en la rampa, para comparar a bordo contra recalculado.
4. La spec define **solo el contenedor**. Los sensores se describen en el propio archivo.

Alternativas descartadas:

- **CSV:** `sprintf` de AVR no formatea `float`, ocupa unas 3 veces más, es lento y no detecta corrupción.
- **Protobuf / nanopb, CBOR, MessagePack:** cuestan flash en el Nano y no resuelven nada que el header
  autodescriptivo no resuelva.
- **Guardar unidades SI en `float`:** el doble de espacio, pierde información y ata el log a la conversión que
  existía el día del vuelo.

## Consecuencias

- Agregar un sensor, o una segunda unidad del mismo, es agregar un stream. La spec y el decoder no cambian.
- Los vuelos viejos se pueden reprocesar con conversiones y algoritmos nuevos.
- Hay que mantener un convertidor por modelo en C++ y en TS, con vectores de prueba compartidos.
- El header JSON de la etapa 1 ocupa ~1,5 KB (ya minificado): los textos fijos van en flash (`PROGMEM`) y se
  escribe una sola vez por archivo, en 3 sectores (`header_size = 1536`).
- Cada registro tiene su propio CRC: un sector corrupto solo pierde los registros afectados y el lector se
  resincroniza.
- El mismo framing sirve para telemetría por radio en el futuro.
