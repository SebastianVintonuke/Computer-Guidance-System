# Architecture Decision Records

Un ADR registra una decisión de diseño importante: el contexto, qué se decidió y qué consecuencias tiene. No se
editan una vez aceptados. Si una decisión cambia, se escribe un ADR nuevo que reemplaza al anterior.

## Índice

| # | Decisión | Estado |
|---|---|---|
| [0001](0001-monorepo.md) | Monorepo con una carpeta por sistema | Aceptado |
| [0002](0002-stack-cpp-platformio-y-typescript.md) | Firmware en C++/PlatformIO, herramientas en TypeScript | Aceptado |
| [0003](0003-log-binario-autodescriptivo-con-datos-crudos.md) | Log binario autodescriptivo con datos crudos | Aceptado |
| [0004](0004-compilar-y-cargar-con-platformio-cli-y-make.md) | Compilar y cargar con PlatformIO por línea de comandos y Make | Aceptado |
| [0005](0005-pico-2-reemplaza-al-nano.md) | La Pi Pico 2 reemplaza al Arduino Nano como primera placa | Aceptado |
| [0006](0006-microsd-para-el-log-y-no-flash-interna.md) | El log va en una microSD y se descarta la flash interna | Aceptado |
| [0007](0007-eje-z-del-cuerpo-hacia-la-nariz.md) | El eje z del cuerpo apunta a la nariz | Aceptado |
| [0008](0008-una-sola-fuente-para-las-constantes.md) | Una sola fuente para las constantes | Aceptado |
| [0009](0009-logs-de-versiones-viejas-con-advertencia.md) | Los logs de versiones viejas se abren con una advertencia | Aceptado |
| [0010](0010-la-sd-se-escribe-desde-el-segundo-nucleo.md) | La microSD se escribe desde el segundo núcleo | Aceptado |

## Plantilla

```markdown
# NNNN — Título

- Estado: Propuesto | Aceptado | Reemplazado por NNNN
- Fecha: AAAA-MM-DD

## Contexto
Qué problema hay y qué restricciones existen.

## Decisión
Qué se decidió.

## Consecuencias
Qué se gana, qué se pierde y qué queda pendiente.
```
