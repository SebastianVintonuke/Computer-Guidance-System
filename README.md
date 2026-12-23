# Computer-Guidance-System

Flight computer and guidance system for a rocket, together with the tools to analyze, simulate and visualize its
flights from the logs.

## Systems

| System | Folder | Status |
|---|---|---|
| Flight firmware (C++ / PlatformIO): state machine, sensors, firing, log | [firmware/](firmware/) | Flew on 2026-11-22 on the Argentum board, with the IMU alone |
| Log format: the contract that ties all the systems together | [log-format/](log-format/) | Spec v1 in use |
| PC tools (TypeScript): log decoder | [tools/](tools/) | The decoder works |
| Hardware: components and wiring | [hardware/](hardware/) | Argentum board, etched and tested |
| Web viewer (Svelte and Three.js) | [viewer/](viewer/) | Opens a log, rebuilds it in 3D and plays it back |
| Replay simulator | — | Future stage |

## Current stage

**Stage 1:** log format and initial system on a Raspberry Pi Pico 2. The first flight was on 2026-11-22: the firmware
detected the launch and the apogee, and gave the firing orders, but no parachute opened. See the
[flight report](docs/flights/README.md) and the [roadmap](docs/roadmap.md), with what is missing before the next one.

## Build and flash

Requires [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) and Node 24 or newer. With
the board connected over USB:

```bash
make dev                       # builds, flashes and shows the board's log, over the console
make flash BOARD=pico2-flight  # flashes the flight version, which stores the log on the microSD card
make sim                       # simulates a flight on the PC, without a board, and shows its log
make viewer                    # opens the web viewer
make help                      # the rest of the commands
```

The firmware versions are listed in [firmware/](firmware/README.md#envs).

## Documentation

- [Architecture](docs/architecture.md): how the flight logic is kept apart from the hardware.
- [State machine](docs/state-machine.md): states, transitions, parameters, arming and firing.
- [Log format](log-format/SPEC.md): specification v1.
- [Roadmap](docs/roadmap.md): stage 1 steps and future stages.
- [Flights](docs/flights/README.md): logs and reports of each flight.
- [Design decisions (ADR)](docs/adr/README.md)

## Repository map

```
├── docs/          architecture, state machine, roadmap, ADRs
│   └── flights/   log and report of each flight
├── log-format/    log spec, per-sensor converters, fixtures
├── firmware/      PlatformIO project: pure core, ports, drivers, targets
├── tools/         TypeScript tools
├── viewer/        flight web viewer
├── shared/        constants shared across systems
└── hardware/      components, wiring, schematics
```

## License

[MIT](LICENSE)
