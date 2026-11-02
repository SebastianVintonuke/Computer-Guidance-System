# 0009 — Los logs de versiones viejas se abren con una advertencia

- Estado: Aceptado
- Fecha: 2026-11-02

## Contexto

La spec exigía que los decoders leyeran todas las versiones anteriores del formato. Como
[`constants.jsonc`](../../shared/constants.jsonc) solo guarda los valores de la versión actual, si una versión nueva cambiara uno, el
decoder tendría que conservar los anteriores.

Esa información no se pierde: cada log guarda su `format_version` y el commit del firmware, y el historial de git tiene las constantes
y el decoder de esa época. Tampoco convenía el caso opuesto, rechazar todo lo viejo, porque muchos cambios de versión podrían no afectar
lo que se quiere mirar.

## Decisión

- **Un log de una versión más vieja se abre igual, con una advertencia** que nombra las dos versiones. El decoder lo intenta leer con las
  reglas actuales, sin conservar las constantes viejas.
- **Si no se puede leer, el error nombra las dos versiones.**
- **Un log de una versión más nueva se sigue rechazando**, porque el decoder no puede saber cómo interpretarlo.
- **Para una lectura exacta,** se usa el decoder del commit de esa versión.

Esto reemplaza la consecuencia "Cambiar el formato" del [ADR 0008](0008-una-sola-fuente-para-las-constantes.md) en lo que dice sobre
conservar los valores anteriores. Sigue valiendo que `SPEC.md` se actualiza a mano en el mismo commit.

## Consecuencias

- **Se gana:** cambiar el formato no obliga a mantener código por cada versión, y cualquier log se puede abrir directamente.
- **Se pierde:** la garantía de que un log viejo se lea bien. Un cambio de estructura hace que el CRC rechace los registros, pero un
  cambio de significado, como una unidad, lo pasa y da valores incorrectos que parecen válidos. Por eso la advertencia tiene que verse
  siempre.
- **Queda pendiente:** si algún día hay vuelos viejos que hay que seguir analizando con frecuencia, se puede conservar en el decoder la
  lectura de esa versión, como un caso puntual.
