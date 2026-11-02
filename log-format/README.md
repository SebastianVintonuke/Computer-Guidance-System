# log-format

Definición del formato de log de vuelo, independiente de cualquier lenguaje. Está fuera de `firmware/` porque
lo usan varios programas:

| Programa | Rol | Implementación |
|---|---|---|
| Firmware (C++) | escribe | `firmware/lib/cgslog/` |
| Herramientas (TypeScript) | leen | `tools/` |
| Visor web | lee | `viewer/`, con el decoder de `tools/` |
| Simulador de replay (etapa futura) | lee | — |

## Contenido

- [SPEC.md](SPEC.md): el contenedor (header JSON, registros, CRC, reglas del lector y versionado). Es la fuente
  de verdad.
- [sensors/](sensors/): un documento por modelo de sensor, con campos crudos, configuración, conversión a SI y
  vectores de prueba.
- [fixtures/](fixtures/): archivos `.BIN` de referencia, cada uno con un `.expected.json` que dice qué tiene
  que decodificar. Los genera el writer del firmware en los tests nativos (paso 1.3 del
  [roadmap](../docs/roadmap.md)).

Fixtures:

| Archivo | Prueba |
|---|---|
| `minimal.BIN` | header + un registro de cada stream |
| `truncated.BIN` | el último registro cortado a la mitad (corte de energía) |
| `corrupt.BIN` | bytes basura y un CRC inválido en el medio (resincronización) |

Cada `make test` los vuelve a generar, y salen idénticos mientras no cambie el writer. Cada `.expected.json` tiene
`format_version`, `header_size`, `session`, `records` (los registros válidos, en orden, con sus valores crudos),
`discarded_bytes` (los descartados al resincronizar) e `incomplete_tail_bytes` (el registro incompleto del final).

## Cómo cambiar el formato

1. Editar [SPEC.md](SPEC.md). Si cambia el contenedor, subir `format_version`; si solo se agregan streams o
   campos, no hace falta.
2. Actualizar [constants.jsonc](../shared/constants.jsonc) si cambia un valor del contenedor, el writer en C++ y regenerar los fixtures.
3. Actualizar el decoder en TypeScript hasta que lea los fixtures nuevos. Los logs de versiones anteriores se abren con una
   advertencia ([ADR 0009](../docs/adr/0009-logs-de-versiones-viejas-con-advertencia.md)).
4. Todo en el mismo commit.

Para agregar un sensor nuevo, se agrega `sensors/<modelo>.md` y sus convertidores. El contenedor no cambia.
