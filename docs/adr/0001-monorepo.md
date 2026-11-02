# 0001 — Monorepo con una carpeta por sistema

- Estado: Aceptado
- Fecha: 2026-10-30

## Contexto

El proyecto tiene varios sistemas que dependen entre sí: el firmware de vuelo, el formato de log, las
herramientas de PC y, más adelante, el simulador y el visor web. Un cambio en el formato de log toca el writer
del firmware, el decoder y los fixtures al mismo tiempo. Hay una sola persona desarrollando.

## Decisión

Un único repositorio con una carpeta de primer nivel por sistema: `firmware/`, `log-format/`, `tools/`,
`hardware/` y `docs/`. Cada carpeta tiene su propio sistema de build (PlatformIO, Node) y su README.

## Consecuencias

- Un cambio de formato se hace en un solo commit que actualiza la spec, el writer, el decoder y los fixtures.
- Los toolchains de C++ y de Node conviven sin mezclarse: cada uno vive en su carpeta.
- Cuando haya CI, conviene filtrar por rutas para no compilar el firmware si solo cambió `tools/`.
