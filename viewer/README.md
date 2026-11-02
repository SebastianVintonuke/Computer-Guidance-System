# viewer

Visor de vuelos: abre un log binario, reconstruye el vuelo y lo reproduce en 3D. Usa [Svelte](https://svelte.dev),
[Three.js](https://threejs.org) y [Vite](https://vite.dev), y requiere Node 24 o más nuevo. El log se lee en el navegador, sin
subirlo a ningún lado.

```bash
make viewer                     # desde la raíz: instala lo que falte y abre el visor en http://localhost:5173
npm --prefix viewer run build   # compila la versión final en viewer/dist/
npm --prefix viewer run check   # verifica tipos con svelte-check
npm --prefix viewer run lint    # verifica el formato y el estilo con Prettier y ESLint
npm --prefix viewer run format  # corrige el formato y el estilo
make test                       # desde la raíz: compila la simulación, que estos tests también usan
npm --prefix viewer test        # solo los tests del visor
```

Para probarlo sin un vuelo real, se puede generar un log con la [simulación](../firmware/README.md#simular-un-vuelo), y después
abrir `vuelo.BIN` en el visor:

```bash
make sim > /dev/null                         # compila la simulación
firmware/.pio/build/sim/program > vuelo.BIN  # genera el log
```

## La página

- **Izquierda:** las etapas del vuelo, con la actual resaltada, y los datos de los sensores en ese momento. Al tocar una etapa,
  la reproducción salta a cuando empezó.
- **Derecha:** el cohete en 3D. Se arrastra con el botón izquierdo para girar la cámara, con el derecho para desplazarla, y se
  usa la rueda para acercarla. La cámara sube y baja con el cohete, y la regla de al lado (una marca por metro, una más larga
  cada 10) muestra que se está moviendo cuando ya no se ve el suelo. Debajo de la altura, un icono con el número del paracaídas
  activo: el 1 (estabilización) desde el apogeo y el 2 (descenso) hasta aterrizar. Se deduce de la etapa, porque el log registra
  la orden de abrirlo, no si se abrió.
- **Abajo, a la izquierda:** un botón que dibuja sobre el cohete los ejes x, y, z del log. Giran con él, porque son los del
  marco del cuerpo: a los que se refieren las lecturas del IMU.
- **Abajo, en el centro:** reproducir, pausar y la línea de tiempo, con una marca por cada cambio de etapa. Se reproduce a
  velocidad real.

## Cómo se reconstruye

El log no guarda la posición ni la orientación, así que [lib/utils/flight/](src/lib/utils/flight/) las calcula. La escena usa
los mismos ejes que el log, con z hacia arriba y el cohete con su nariz en +z ([ADR 0007](../docs/adr/0007-eje-z-del-cuerpo-hacia-la-nariz.md)):

- **Altura:** la del barómetro, promediada en ±0,2 s para sacar el ruido e interpolada entre muestras. Antes del despegue es 0.
- **Orientación:** integra el giroscopio desde el despegue, y supone que hasta entonces el cohete estaba vertical.

Sirven para ver el vuelo, no para medirlo:

- Nada corrige la deriva del giroscopio, así que el error de orientación crece durante el vuelo. Si un giro supera el rango del
  sensor, también se pierde esa parte de la rotación.
- La rampa se considera vertical. No se usa el acelerómetro para medir su inclinación real.
- Sin GPS no hay desplazamiento horizontal: el cohete solo sube y baja.

Los datos del panel son los del log, sin promediar: los últimos que hubo hasta ese momento. Si llevan más de 2 s sin renovarse,
como la IMU en espera, el panel lo avisa.

Un log de una versión anterior del formato se abre igual, con una advertencia en el panel, porque sus valores pueden ser incorrectos
([ADR 0009](../docs/adr/0009-logs-de-versiones-viejas-con-advertencia.md)). Uno de una versión más nueva se rechaza.

## Estructura

Las convenciones del código están en [CLAUDE.md](CLAUDE.md).

- **Reconstrucción** ([lib/utils/flight/](src/lib/utils/flight/)): de los bytes del log a las etapas, los sensores, la altura y la
  orientación, con el [decoder de tools/](../tools/README.md). No depende del navegador, así que se prueba en Node.
- **Reproducción** ([flightPlayer.svelte.ts](src/lib/utils/flight/flightPlayer.svelte.ts)): guarda el momento actual, que todos
  comparten, y lo avanza en tiempo real.
- **Modelo** ([rocketModel.ts](src/lib/utils/rocket/rocketModel.ts)): arma el cohete con un tubo, una ojiva y aletas, y [rocketLabel.ts](src/lib/utils/rocket/rocketLabel.ts)
  le escribe el nombre. Copia de forma esquemática al Argentum I: sus medidas, en metros, están en `DEFAULT_ROCKET`, y son a ojo
  porque salen de una foto.
- **Escena** ([rocketScene.ts](src/lib/utils/rocket/rocketScene.ts)): la cámara, las luces, el suelo y la regla. No depende de
  Svelte.
- **Estilos** ([lib/styles/](src/lib/styles/)): colores, espaciado, tipografía y clases de layout, compartidos por todo el visor.
- **Componentes** ([lib/components/](src/lib/components/)): genéricos, no saben nada de vuelos. Cada uno tiene su carpeta, con su
  `.svelte` y su `.scss`.
- **Páginas** ([pages/](src/pages/)): `start-page` y `flight-page` conectan la lógica con los componentes. Qué se muestra y con
  qué textos se decide en [flight-page.render.ts](src/pages/flight-page/flight-page.render.ts). [app.svelte](src/app.svelte) abre
  el archivo y elige la página.
