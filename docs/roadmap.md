# Roadmap

The port is delivered in phases. Each phase ends in a playable, verifiable
build, so the project is always in a shippable state.

## Phase 0 — Scaffolding (complete)

Goal: prove the toolchain end to end.

- [x] Repository, license, contributing, CI, ADRs.
- [x] `hello-riv` title screen cartridge.
- [x] Verified on a Linux machine with the RIV SDK. The cartridge builds,
  boots, reaches the menu and writes an output card; determinism was
  confirmed on the RISC-V target by comparing machine root hashes.

Exit criteria: a `.sqfs` cartridge plays in the web emulator and produces an
output card on replay.

## Phase 1 — Data layer (`src/core`) (complete)

- [x] CSV parser for `classes.csv`, `skills.csv`, `game_config.csv`.
- [x] Typed structs mirroring the Godot `CharacterClassDefinition`,
  `SkillDefinition`, `RaceDefinition`, `GameConfig`.
- [x] Native unit tests for the parser (`test_csv`, `test_config`, `test_race`, `test_database`).
- [x] **Parity check**: loaded values must match the Godot data exactly (`test_parity`).

## Phase 2 — Battle core (`src/gameplay`) + parity

- [x] Port `stats`, `damage`, `enemy`, `player_character`, `battle_simulation`.
- [x] Fixed-point maths; explicit seeded PRNG; no `riv.h`.
- [x] **Golden parity fixtures** generated from the Godot `BattleSimulation`
  (headless) and asserted against the C port.
- [x] Pulled in their dependencies `armor`, `armor_generator` (armour rolls) and
  `CombatStatus` (status effects), which the battle core needs but the original
  roadmap listed for later phases.

## Phase 3 — Full run (`src/gameplay`) (complete)

- [x] `skill_pool` — the mutable pool of available skill copies.
- [x] `skill_shop` — offers, buying/selling, refresh and 3-into-1 merging.
- [x] `armor_generator` choice rolls (`rg_armor_gen_roll_choices`).
- [x] `game_run` — lifecycle, class drafts, armour rewards and shop economy,
  with the run's RNG seeded explicitly (see ADR-0006).
- [x] Seed the run RNG from an external seed carried by the RIV input card
  (wired up in `src/riv` in Phase 5).

Every new piece is anchored by a golden fixture generated from the headless
Godot (`skill_pool.csv`, `skill_shop.csv`, `armor_choices.csv`, `game_run.csv`,
`randf.csv`).

## Phase 4 — UI (`src/ui`)

- Menus, race/class selection, draft, shop and battle, software-rendered at
  240x136 (see ADR-0003).
- [x] Title menu and race selection.
- [x] Shop (offers/rotation cursor, buy/sell/swap/refresh, armour-reward modal).
- [x] Battle (turn-by-turn, rotations, outcome overlay).
- [x] Class draft and the game-over/run-complete screen.
- [x] App controller driving the phase machine (`src/riv/rg_app`), decoding
  input and applying the kernels' intents to `src/gameplay`.
- [x] Presentation feedback: key repeat for directions, an input lock and a
  curtain on screen changes, and frame-stamped effects in every screen
  (sliding cursors, draining gauges with a "chip" trail, floating damage numbers,
  a dither impact flash). Proven never to reach the outcard — see ADR-0008.
- [ ] Re-quantise the dark-fantasy art direction into the `src/ui` renderer.

The pure kernels (`rg_ui_*`) hold no `<riv.h>` and are covered by the native
tests; only `rg_ui_draw` and `src/riv` talk to libriv (see ADR-0007).

## Phase 5 — Output card & game parameters (complete)

- [x] Finalise the output card schema (see ADR-0004) as the NFT payload: the
  `run` and `build` sections are written by `src/core/rg_outcard`, with the
  gameplay-to-primitive mapping in `rg_ui_app_format_outcard`.
- [x] Expose an external initial seed and wire it into `rg_game_run_start`.
  It arrives through the RIV **input card** (`riv->incard`) rather than a
  game-parameters field — libriv exposes no such field, and the input card is
  what a replay re-submits, so it is the only channel that survives on-chain
  verification. See `src/core/rg_run_seed`.

## Phase 6 — Publish

- Exercise the combat path on RISC-V with a recorded replay — the one
  piece of determinism still unverified (boot, menu and seed handling
  already reproduce bit-for-bit across runs).
- Balance pass, iterating on the CSVs with the dashboard (`make dashboard`).
- Polish (audio, feedback).
- Submit the cartridge to RIVES.
- Publish the build-in-public devlog.

## Beyond the cartridge (application layer)

Out of scope for this repo, but designed for: a mint that consumes the
**verified** output card from the rollup notice, with commit-reveal against
replay theft and an external seed source against rerolling.