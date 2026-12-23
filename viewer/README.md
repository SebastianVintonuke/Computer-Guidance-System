# viewer

Flight viewer: it opens a binary log, rebuilds the flight and plays it back in 3D. It uses [Svelte](https://svelte.dev),
[Three.js](https://threejs.org) and [Vite](https://vite.dev), and requires Node 24 or newer. The log is read in the
browser, without uploading it anywhere.

```bash
make viewer                     # from the root: installs what is missing and opens the viewer at http://localhost:5173
npm --prefix viewer run build   # builds the final version into viewer/dist/
npm --prefix viewer run check   # checks types with svelte-check
npm --prefix viewer run lint    # checks format and style with Prettier and ESLint
npm --prefix viewer run format  # fixes format and style
make test                       # from the root: builds the simulation, which these tests also use
npm --prefix viewer test        # only the viewer's tests
```

To try it without a real flight, a log can be generated with the
[simulation](../firmware/README.md#simulating-a-flight), and then `flight.BIN` opened in the viewer:

```bash
make sim > /dev/null                          # builds the simulation
firmware/.pio/build/sim/program > flight.BIN  # generates the log
```

## The page

- **Left:** the flight stages, with the current one highlighted, and the sensor data at that moment. Clicking a stage
  jumps the playback to when it started.
- **Right:** the rocket in 3D. Drag with the left button to orbit the camera, with the right one to pan it, and use the
  wheel to zoom in. The camera rises and falls with the rocket, and the ruler beside it (one mark per meter, a longer one
  every 10) shows that it is moving once the ground is out of sight. Below the altitude, an icon with the number of the
  active parachute: 1 (stabilization) from apogee and 2 (descent) until landing. It is inferred from the stage, because
  the log records the order to open it, not whether it opened.
- **Bottom left:** a button that draws the log's x, y, z axes over the rocket. They rotate with it, because they are the
  body frame's: the ones the IMU readings refer to.
- **Bottom center:** play, pause and the timeline, with a mark for each stage change. It plays back at real speed.

## How it is rebuilt

The log does not store the position or the attitude, so [lib/utils/flight/](src/lib/utils/flight/) computes them. The
scene uses the same axes as the log, with z up and the rocket with its nose at +z
([ADR 0007](../docs/adr/0007-body-z-axis-toward-the-nose.md)):

- **Altitude:** the barometer's, averaged over ±0.2 s to remove the noise and interpolated between samples. Before
  launch it is 0.
- **Attitude:** integrates the gyroscope from launch, and assumes the rocket was vertical until then.

They are for watching the flight, not for measuring it:

- Nothing corrects the gyroscope's drift, so the attitude error grows during the flight. If a rotation exceeds the
  sensor's range, that part of the rotation is lost too.
- The rail is taken as vertical. The accelerometer is not used to measure its real tilt.
- Without GPS there is no horizontal movement: the rocket only goes up and down.

The panel's data is the log's, not averaged: the latest there was up to that moment. If it has not been refreshed for
over 2 s, like the IMU while waiting, the panel says so.

A log from an earlier version of the format still opens, with a warning in the panel, because its values may be wrong
([ADR 0009](../docs/adr/0009-older-log-versions-with-a-warning.md)). One from a newer version is rejected.

## Structure

The code conventions are in [CLAUDE.md](CLAUDE.md).

- **Rebuilding** ([lib/utils/flight/](src/lib/utils/flight/)): from the log's bytes to the stages, the sensors, the
  altitude and the attitude, with the [decoder in tools/](../tools/README.md). It does not depend on the browser, so it
  is tested on Node.
- **Playback** ([flightPlayer.svelte.ts](src/lib/utils/flight/flightPlayer.svelte.ts)): keeps the current moment, which
  everything shares, and advances it in real time.
- **Model** ([rocketModel.ts](src/lib/utils/rocket/rocketModel.ts)): builds the rocket from a tube, a nose cone and fins,
  and [rocketLabel.ts](src/lib/utils/rocket/rocketLabel.ts) writes its name on it. It is a schematic copy of the
  Argentum I: its measurements, in meters, are in `DEFAULT_ROCKET`, and they are eyeballed because they come from a photo.
- **Scene** ([rocketScene.ts](src/lib/utils/rocket/rocketScene.ts)): the camera, the lights, the ground and the ruler. It
  does not depend on Svelte.
- **Styles** ([lib/styles/](src/lib/styles/)): colors, spacing, typography and layout classes, shared by the whole
  viewer.
- **Components** ([lib/components/](src/lib/components/)): generic, they know nothing about flights. Each one has its
  folder, with its `.svelte` and its `.scss`.
- **Pages** ([pages/](src/pages/)): `start-page` and `flight-page` connect the logic to the components. What is shown and
  with which texts is decided in [flight-page.render.ts](src/pages/flight-page/flight-page.render.ts).
  [app.svelte](src/app.svelte) opens the file and picks the page.
