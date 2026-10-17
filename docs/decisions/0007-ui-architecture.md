# ADR-0007: UI split — a pure presentation kernel with a thin libriv renderer

- **Status:** Accepted
- **Date:** 2026-10-17

## Context

Phase 4 ports the game's presentation: a title menu, race/class selection, a
class draft, the shop and the battle screen, all software-rendered at 240x136
(ADR-0003). The original is ~2,400 lines of Godot UI code that freely mixes
layout, state and drawing.

Two constraints shape how we port it:

- **The layer rule.** `src/core` and `src/gameplay` are pure C99 and never
  include `<riv.h>`; only `src/ui` and `src/riv` may. `src/ui` reads gameplay
  state and emits intents; it never mutates state directly.
- **The verification gap.** The RIV SDK is not installed, so the UI cannot be
  built or run here. `make lint` (a syntax check against the pinned `riv.h`) is
  the *only* automated gate a libriv-drawing module can pass today. The
  parity-fixture approach that anchors the gameplay layers does not apply to
  pixels.

Left unchecked, that gap would mean a phase's worth of code that no test ever
executes. We want as much of the screens' behaviour as possible to be verifiable
on the host, right now.

## Decision

Split the presentation in two, and keep the application glue in the platform
layer:

- **A pure presentation kernel in `src/ui`** (`rg_ui_*.c/.h`, never including
  `<riv.h>`): screen-local state (cursors, tabs, focus, scroll, turn stepping),
  navigation and layout maths, fixed-point text formatting, and the mapping of
  abstract actions to *intents*. This is compiled into the native test suite and
  covered by `tests/test_ui_*.c`.
- **A thin libriv renderer in `src/ui`** (`rg_ui_draw.c`, the only UI file that
  includes `<riv.h>`): it translates the kernel's state plus the gameplay state
  into `riv_draw_*` calls and nothing else. It is deliberately mechanical, to
  minimise the untested surface.
- **The application controller in `src/riv`**: it owns the database, the run,
  the battle and the UI state, decodes RIV key states into `rg_ui_action_t`,
  feeds actions to the kernel, applies the returned intents to `src/gameplay`,
  and calls the renderer. `src/riv` is already the platform/entry layer, so this
  keeps every `<riv.h>` call on the two allowed layers.

Screens reason in **semantic colour roles** (background, panel, text,
highlight, …), not palette indices, so the palette can be re-quantised later
without touching layout code. Input is **keyboard-only**: libriv exposes no
pointer.

## Alternatives considered

- **Direct screen controllers that also draw** (closest to the original). Less
  ceremony, but almost everything would be unreachable by the tests until the
  SDK lands — exactly the risk this ADR exists to avoid.
- **A generic view-model/draw-list** (build a list of primitives, then render).
  Maximally testable, but heavy ceremony that obscures the layout; rejected as
  over-engineering for five screens.
- **Everything in `src/riv`.** Fewer layers, but it muddies the documented
  boundary that `src/ui` is where presentation lives.

## Consequences

- Most Phase 4 behaviour is unit-testable natively; only the renderer is gated
  by `make lint` alone until the RIV SDK is available.
- The renderer must stay "dumb": if logic creeps into it, it becomes invisible
  to the tests. New behaviour belongs in the kernel.
- Determinism is unaffected: the UI only *reads* gameplay state and emits
  intents, and never touches the RNG or wall-clock.
