# Computer-Guidance-System

Computadora de vuelo y sistema de guiado para un cohete, junto con las herramientas para analizar, simular y
visualizar sus vuelos a partir de los logs.

## Sistemas

| Sistema | Carpeta | Estado |
|---|---|---|
| Firmware de vuelo (C++ / PlatformIO): máquina de estados, sensores, disparo, log | [firmware/](firmware/) | Voló el 2026-11-22 en la placa Argentum, solo con la IMU |
| Formato de log: el contrato que une a todos los sistemas | [log-format/](log-format/) | Spec v1 en uso |
| Herramientas de PC (TypeScript): decoder de logs | [tools/](tools/) | El decoder funciona |
| Hardware: componentes y conexiones | [hardware/](hardware/) | Placa Argentum, grabada y probada |
| Visor web (Svelte y Three.js) | [viewer/](viewer/) | Abre un log, lo reconstruye en 3D y lo reproduce |
| Simulador de replay | — | Etapa futura |

## Etapa actual

**Etapa 1:** formato de log y sistema inicial en una Raspberry Pi Pico 2. El primer vuelo fue el 2026-11-22: el
firmware detectó el despegue y el apogeo, y dio las órdenes de disparo, pero ningún paracaídas abrió. Ver el
[informe del vuelo](docs/vuelos/README.md) y el [roadmap](docs/roadmap.md), con lo que falta antes del próximo.

## Compilar y cargar

Requiere [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) y Node 24 o más nuevo. Con
la placa conectada por USB:

```bash
make dev                      # compila, carga y muestra el log de la placa, por consola
make flash BOARD=pico2-vuelo  # carga la versión de vuelo, que guarda el log en la microSD
make sim                      # simula un vuelo en la PC, sin placa, y muestra su log
make viewer                   # abre el visor web
make help                     # el resto de los comandos
```

Las versiones del firmware están en [firmware/](firmware/README.md#envs).

## Documentación

- [Arquitectura](docs/architecture.md): cómo se separa la lógica de vuelo del hardware.
- [Máquina de estados](docs/state-machine.md): estados, transiciones, parámetros, armado y disparo.
- [Formato de log](log-format/SPEC.md): especificación v1.
- [Roadmap](docs/roadmap.md): pasos de la etapa 1 y etapas futuras.
- [Vuelos](docs/vuelos/README.md): logs e informes de cada vuelo.
- [Decisiones de diseño (ADR)](docs/adr/README.md)

## Mapa del repositorio

```
├── docs/          arquitectura, máquina de estados, roadmap, ADRs
│   └── vuelos/    log e informe de cada vuelo
├── log-format/    spec del log, convertidores por sensor, fixtures
├── firmware/      proyecto PlatformIO: core puro, puertos, drivers, targets
├── tools/         herramientas TypeScript
├── viewer/        visor web de vuelos
├── shared/        constantes compartidas entre sistemas
└── hardware/      componentes, conexiones, esquemáticos
```

## Licencia

[MIT](LICENSE)
