# 0008 — Una sola fuente para las constantes

- Estado: Aceptado
- Fecha: 2026-11-02

## Contexto

Había valores repetidos a mano: la gravedad, las sensibilidades del MPU6050 y el byte de sync, en C++ y en TypeScript; las tasas
de muestreo, en `ratesFor()` y en el header del log; los parámetros de vuelo, en el código y en la documentación. Coincidían, pero
nada avisaba si dejaban de coincidir. Por ejemplo, un `reason` nuevo podía quedar fuera del header sin que fallara ningún test.

## Decisión

- **Una sola fuente:** `shared/constants.jsonc` guarda lo que cambia con la configuración de vuelo y lo que comparten el firmware
  y el decoder. Es JSONC para poder comentar cada valor.
- **Generación:** `shared/generate_constants.py` genera un `.h` para el firmware en cada compilación, y un `.ts` versionado para
  `tools/`, que así sigue funcionando sin instalar ni compilar nada. `make test` falla si el `.ts` quedó desactualizado.
- **Sin números sueltos en el código:** cada valor tiene una constante con nombre. Si la usa un único archivo, queda en ese archivo;
  si se comparte, en un `.h`.
- **Valores del fabricante:** los registros y los identificadores van con el driver de su sensor, porque no dependen de la placa.
  Los pines van con su placa.
- **La documentación nombra los parámetros de vuelo** y enlaza a la fuente, sin repetir sus valores.
- **La configuración de un vuelo se lee siempre del header de su log** ([ADR 0003](0003-log-binario-autodescriptivo-con-datos-crudos.md)).
  Un vuelo viejo voló con sus propios umbrales. Por eso el `.ts` generado no incluye `flight` ni `rates`.

Excepciones:

- **Documentos con valores:** `log-format/SPEC.md` y `log-format/sensors/`, que son un contrato independiente del código e incluyen
  vectores de prueba; los ADR, que son históricos; el cableado de `hardware/`; y las mediciones observadas.
- **Código con números:** los triviales como `0` o `1`, y los coeficientes de una fórmula de la hoja de datos, que solo tienen
  sentido dentro de ella.
- **Comprobaciones independientes:** los tests, sus vectores y los sensores falsos de la simulación conservan sus propios valores.
  Si leyeran la misma fuente, un valor equivocado pasaría igual.

## Consecuencias

- **Se gana:** cambiar un valor compartido se hace en un solo lugar, y las copias no pueden quedar distintas.
- **Se pierde:** compilar requiere un paso de generación, escrito en Python, que PlatformIO ya necesita para funcionar.
- **Cambiar el formato:** el archivo solo guarda los valores de la versión actual. Si `format_version` cambia uno, el decoder tiene que
  conservar el valor anterior para seguir leyendo logs viejos. Además, `SPEC.md` se actualiza a mano en el mismo commit.
- **Ajustar umbrales y tasas:** puede hacer fallar los tests que fijan los valores por defecto, y es intencional. Si cambian las tasas,
  también cambian los fixtures, porque su header declara `rate_hz`.
- **Sin control automático:** la regla de los números y de los `.md` se cuida al revisar. Las copias compartidas sí desaparecen, porque
  salen de la fuente.
