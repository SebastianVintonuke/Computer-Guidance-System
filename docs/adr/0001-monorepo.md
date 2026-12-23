# 0001 — Monorepo with one folder per system

- Status: Accepted
- Date: 2026-10-30

## Context

The project has several systems that depend on each other: the flight firmware, the log format, the PC tools and,
later, the simulator and the web viewer. A change to the log format touches the firmware's writer, the decoder and the
fixtures at the same time. One person is developing it.

## Decision

A single repository with one top-level folder per system: `firmware/`, `log-format/`, `tools/`, `hardware/` and
`docs/`. Each folder has its own build system (PlatformIO, Node) and its own README.

## Consequences

- A format change is made in a single commit that updates the spec, the writer, the decoder and the fixtures.
- The C++ and Node toolchains live side by side without mixing: each one stays in its folder.
- Once there is CI, it should filter by path so that the firmware is not built when only `tools/` changed.
