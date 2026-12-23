# tools

Herramientas de PC en TypeScript. Requieren Node 24 o más nuevo, que ejecuta TypeScript directamente: para usarlas no
hace falta instalar ni compilar nada.

## Decoder de logs

Lee un log según [SPEC.md](../log-format/SPEC.md), de un archivo o de un pipe. En el mismo formato se ven un `.BIN` y una
placa en vivo.

```bash
cgs decode CGS00001.BIN              # una línea de texto por registro
cgs decode CGS00001.BIN --out vuelo/ # un CSV por stream: vuelo/imu0.csv, vuelo/baro0.csv, ...
cat CGS00001.BIN | cgs decode        # lo mismo, por un pipe
```

`cgs` es `node --disable-warning=ExperimentalWarning tools/src/cli.ts`, desde la raíz del repo. Cada registro es una línea
con su tiempo en segundos, su stream, sus valores crudos (los enums y los bits, por nombre) y sus valores en SI:

```text
1.000000 imu0 ax=0 ay=0 az=2048 gx=0 gy=0 gz=164 | ax_ms2=0.0000 ay_ms2=0.0000 az_ms2=9.8066 gx_rads=0.0000 gy_rads=0.0000 gz_rads=0.1745 a_g=1.0000 saturated=0
1.020000 state from=POWERED_ON to=ARMED reason=ARM_SWITCH_ON
```

Las líneas salen por stdout, así que se pueden filtrar con pipes. Al terminar, por stderr, sale un resumen con la cantidad
de registros por stream, el hueco de tiempo más largo y los bytes descartados.

Un log de una versión anterior del formato se intenta leer igual, con una advertencia por stderr, porque sus valores pueden ser
incorrectos ([ADR 0009](../docs/adr/0009-logs-de-versiones-viejas-con-advertencia.md)). Uno de una versión más nueva se rechaza.

**Error conocido:** el tiempo de la placa (`micros()`) vuelve a 0 cada 71,6 min, y el decoder corrige ese salto por separado en
cada stream. En un log más largo, los streams poco frecuentes (`state`, `calib`) pueden quedar corridos en múltiplos de
4294,967 s. Hay que corregirlo en un solo reloj, en el orden del archivo, como se hizo en el análisis del
[primer vuelo](../docs/vuelos/README.md).

## Ver una placa en vivo

`make monitor` pone el puerto en modo binario y lo conecta al decoder. Para filtrar o guardar, se arma el pipe a mano:

```bash
(stty raw -echo; exec cat) < /dev/ttyACM0 | cgs decode | grep --line-buffered -E ' (state|status) '
(stty raw -echo; exec cat) < /dev/ttyACM0 | tee vuelo.BIN | cgs decode
```

El firmware envía el header una sola vez al arrancar. Por eso hay que abrir el pipe antes de que pasen los 30 s que la
placa espera, y si se cierra, hay que reiniciar la placa para volver a leerla.

## Estructura

- **Decoder genérico** ([decoder.ts](src/decoder.ts)): lee cualquier stream a partir del header, sin conocer el sensor,
  aunque los bytes lleguen de a pedazos. No depende de Node, porque el [visor web](../viewer/README.md) lo usa en el navegador.
- **Convertidores por modelo** ([models/](src/models/)): uno por cada documento de [sensors/](../log-format/sensors/).
  [convert.ts](src/convert.ts) les pasa el bias y la presión de referencia del stream `calib`.
- **Formato de salida** ([format.ts](src/format.ts)) y **CLI** ([cli.ts](src/cli.ts)).
- **Constantes** ([generated_constants.ts](src/generated_constants.ts)): generadas desde [constants.jsonc](../shared/constants.jsonc).
  No incluye la configuración de vuelo, que siempre se lee del header del log.

## Tests

Los tests corren contra [fixtures/](../log-format/fixtures/) y contra los vectores de prueba de cada sensor.

```bash
make test                     # desde la raíz: primero el firmware, que regenera los fixtures
npm --prefix tools test       # solo el decoder
npm --prefix tools install    # una vez, para poder verificar tipos
npm --prefix tools run check  # verifica tipos con tsc
```
