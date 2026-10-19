# ADR-0008: Presentation effects — frame-stamped state, never an outcome

- **Status:** Accepted
- **Date:** 2026-10-18

## Context

Phase 4 made every screen *correct* but static: a cursor teleports, an HP bar
snaps, a screen hard-cuts. The game reads as unresponsive even though it answers
every input, because nothing on screen *moves* between two actions.

We want feedback — a cursor that slides, a bar that drains, a number that floats
off a struck portrait, a screen that arrives rather than cuts — without spending
the one property the whole project exists for:

> A run must be a pure function of `(seed, inputs, frame)`.

libriv offers no blending and no scene graph, so effects cannot be layered
declaratively; every pixel is an explicit `riv_draw_*` call whose arguments must
themselves be reproducible. And `src/core`/`src/gameplay` are frozen as pure C99
with no platform dependency, so whatever we add must not leak downward.

## Decision

**Presentation effects are frame-stamped state, written on the update path and
only read by the renderer.** Concretely:

- **`src/ui/rg_ui_fx.[ch]`** is the vocabulary: integer-only helpers
  (`rg_fx_ramp`, `rg_fx_ease_out`, `rg_fx_blink`, `rg_fx_breath`,
  `rg_fx_approach`, `rg_fx_running`, `rg_fx_elapsed`) that are pure functions of
  the stamps they are given. `RG_FX_NEVER` means "never started" and every helper
  treats it as *settled*, never mid-flight. It has no `<riv.h>` dependency and is
  covered by `tests/test_ui_fx.c`.
- **Each screen kernel carries its own stamps** (`move_frame`, `enter_frame`,
  `action_frame`, `result_frame`, …) written only by explicit `note_*` / `enter`
  / `animate` calls — never implicitly, never by the renderer. `animate` runs
  once per update; `draw` runs after it and only reads.
- **The renderer interpolates from those stamps.** It holds no state of its own,
  so it can be re-entered at any frame and produce the same pixels.
- **Nothing here reaches the output card.** The outcard is written from gameplay
  state alone (ADR-0004); an effect can change how a run *looks* and must never
  change what it *was*.

### Why stamped state and not a clock

Reading a frame counter inside the renderer would work for a local build and
break on-chain: the machine replays a recorded run, and the presentation must
re-derive itself from the replay rather than from "how long since I started".
Tying every effect to the frame its *cause* happened makes the effect a function
of the run's history, which is exactly what the Cartesi Machine can reproduce.

### Input: repetition and the lock

- **Key repeat applies to directions only** (`RG_UI_ACTION_UP/DOWN/LEFT/RIGHT`),
  via `riv_is_key_repeat_press(key, delay, rate)` with delay 20 / rate 20 — one
  step every 3 frames at 60fps. A held arrow walks a list; a held confirm would
  buy items or end turns, so confirm-like actions stay strictly edge-driven. The
  whitelist lives in `rg_ui_binding_fires` so there is one place to audit.
- **`RG_UI_TRANSITION_FRAMES = 8`** frames after a screen change swallow input
  (`rg_ui_app_set_screen` arms `input_lock_until`). This is what stops a held
  ENTER on the game-over screen from bouncing straight into a new run on the same
  key, and what keeps the transition curtain from being punched through.
- The same 8 frames are the curtain's own length, so the lock and the wipe are
  one idea: the screen goes dark, and while it is dark nothing is listening.

### Dither instead of alpha

libriv has no blending, so "flash" and "haze" are half-tone overlays:
`tools/make_dither.py` generates `dither.png` (25% HIGHLIGHT, full-screen impact
after a turn) and `dither_hit.png` (50% BONE4, a struck portrait), each a pure
function of `(x, y)` — `(x + y) % period == 0` — so the assets regenerate
byte-identically and are audited from the generator alone. Index 0 in the mask is
the colour key, so one blit paints light over whatever is behind it.

## Alternatives considered

- **A scene graph / tween list** (add a tween, let the engine compose it).
  Flexible, but it is runtime-managed mutable state in a codebase whose whole
  contract is that the next frame is derivable; and it would live in the one
  layer that cannot be unit-tested without the SDK. Rejected as ceremony the
  five screens do not need.
- **Free-running time** (`riv->frame` deltas, or a `now` argument). Simple, but
  the effect stops being a function of the run and becomes a function of when
  the process happened to start — unverifiable on-chain. Rejected.
- **Animating in the renderer with a local counter** (the screen "owns" its own
  animation clock). Keeps the kernels untouched, but the renderer is the only UI
  file without tests; putting behaviour there makes it invisible to the suite.
  Rejected on ADR-0007's terms: behaviour belongs in the kernel.
- **Feeding effects back into the update as if they were state** (e.g. an
  animation flag that gates a decision). Would make the outcard depend on
  presentation and break reproducibility outright. Rejected.

## Consequences

- **The determinism guard splits in two**, and both are cheap to run:
  - *Presentation-only* changes leave the outcard **byte-identical** at a given
    frame (`tools/outcard_guard.sh`, compare before/after).
  - *Input-behaviour* changes (repeat, the lock) legitimately change the outcard,
    so the guard is instead that **two runs with the same inputs produce
    identical outcards** — the invariant, restated.
- Effects are unit-testable on the host: `tests/test_ui_fx_stamps.c` pins that a
  fresh kernel has no effect running, that a stamp is written only on a real
  change, and that eased read-outs converge exactly rather than hovering (the
  HP chip is the bar one beat ago in a ring, not a second easing, precisely so
  the sliver of lost ground disappears when the bar settles).
- Adding an effect means adding a stamp and a `note_*` call; the renderer stays
  mechanical and the animation stays reachable by the tests.
- **`src/core` and `src/gameplay` are untouched.** `rg_ui_fx` lives in `src/ui`
  and depends on nothing below it, so the layer rule holds and the pure layers
  still build without `riv.h`.
- A subtle hazard is worth recording: libriv only clears `press` on a *real* key
  transition, so the dev autoplay harness in `src/riv/main.c` must clear the
  flags it fabricates every frame — otherwise a scripted tap sticks forever and
  every screen advances on every frame. The harness is `#ifdef RG_UI_AUTOPLAY`
  and is only ever built by `make devbuild`, into `ravengrounds-dev.sqfs`;
  keeping it out of the shipped cartridge's *filename* as well as its sources
  is what stops a stray build from making the game play itself.
