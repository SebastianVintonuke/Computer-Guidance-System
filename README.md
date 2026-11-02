# Computer-Guidance-System

Computadora de vuelo y sistema de guiado para un cohete, junto con las herramientas para analizar, simular y
visualizar sus vuelos a partir de los logs.

## Sistemas

| Sistema | Carpeta | Estado |
|---|---|---|
| Firmware de vuelo (C++ / PlatformIO): máquina de estados, sensores, log | [firmware/](firmware/) | Etapa 1: lee el MPU6050 y el BMP280 en el Pico 2 |
| Formato de log: el contrato que une a todos los sistemas | [log-format/](log-format/) | Spec v1 en borrador |
| Herramientas de PC (TypeScript): decoder de logs | [tools/](tools/) | Etapa 1: el decoder funciona |
| Hardware: componentes y conexiones | [hardware/](hardware/) | Etapa 1 |
| Visor web (Svelte y Three.js) | [viewer/](viewer/) | Iniciado: abre un log, lo reconstruye en 3D y lo reproduce |
| Simulador de replay | — | Etapa futura |

## Etapa actual

**Etapa 1:** formato de log y sistema inicial en una Raspberry Pi Pico 2 con MPU6050, BMP280 y microSD. Ver el
[roadmap](docs/roadmap.md).

## Compilar y cargar

Requiere [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) y Node 24 o más nuevo. Con
la placa conectada por USB:

```bash
make dev       # compila, carga y muestra el log de la placa
make sim       # simula un vuelo en la PC, sin placa, y muestra su log
make viewer    # abre el visor web
make help      # el resto de los comandos
```

## Documentación

- [Arquitectura](docs/architecture.md): cómo se separa la lógica de vuelo del hardware.
- [Máquina de estados](docs/state-machine.md): estados, transiciones y parámetros.
- [Formato de log](log-format/SPEC.md): especificación v1.
- [Roadmap](docs/roadmap.md): pasos de la etapa 1 y etapas futuras.
- [Decisiones de diseño (ADR)](docs/adr/README.md)

## Mapa del repositorio

```
├── docs/          arquitectura, máquina de estados, roadmap, ADRs
├── log-format/    spec del log, convertidores por sensor, fixtures
├── firmware/      proyecto PlatformIO: core puro, puertos, drivers, targets
├── tools/         herramientas TypeScript
├── viewer/        visor web de vuelos
├── shared/        constantes compartidas entre sistemas
└── hardware/      componentes, conexiones, esquemáticos
```

## Licencia

[MIT](LICENSE)
