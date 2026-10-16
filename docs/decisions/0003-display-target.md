# ADR-0003: Display target of 240x136 at 60 FPS

- **Status:** Accepted
- **Date:** 2026-10-16

## Context

The RIV emulator runs the game inside the Cartesi Machine, where rendering is
software-only and the CPU is roughly comparable to a 100 MHz machine. The
default RIV canvas is 256x256, but the game is a landscape UI (menus, draft,
shop and battle panels) whose Godot original used a 16:9-style layout.

Rendering cost scales with pixel count. A smaller canvas leaves more of the
instruction budget for game logic, and also keeps the recorded frame data
small.

## Decision

Target a **240x136 canvas at 60 FPS**, using the 32-colour RIV default palette
initially (a custom dark-fantasy palette is a later, separate decision).

240x136 is 16:9-ish, matches the original layout orientation, and is a common
retro resolution that reads well with the 5x7 and 3x5 built-in fonts.

## Alternatives considered

- **256x256 (RIV default)** — square, wastes vertical space for a landscape UI
  and costs ~2.4x the pixels of 240x136.
- **320x200** — the classic DOOM target, but nearly 2x the pixels; safe enough
  for DOOM, yet leaves less headroom for our own game logic.
- **Larger/high-res** — out of the question under software rendering.

## Consequences

- More of the instruction budget is available for deterministic game logic.
- UI layout will be authored against a fixed 240x136 reference.
- Revisiting this (e.g. moving to a custom palette or different resolution) is
  cheap while the UI is young, but gets expensive later — hence this ADR.
