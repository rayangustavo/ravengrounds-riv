# Roadmap

The port is delivered in phases. Each phase ends in a playable, verifiable
build, so the project is always in a shippable state.

## Phase 0 — Scaffolding (complete)

Goal: prove the toolchain end to end.

- [x] Repository, license, contributing, CI, ADRs.
- [x] `hello-riv` title screen cartridge.
- [ ] Verified on a Linux machine with the RIV SDK (tracked in issues).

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
- [ ] Seed the run RNG from RIV game parameters (needs `src/riv`; Phase 5).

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
- [ ] Re-quantise the dark-fantasy art direction into the `src/ui` renderer.

The pure kernels (`rg_ui_*`) hold no `<riv.h>` and are covered by the native
tests; only `rg_ui_draw` and `src/riv` talk to libriv (see ADR-0007).

## Phase 5 — Output card & game parameters

- Finalise the output card schema (see ADR-0004) as the NFT payload.
- Expose an external initial seed as a game parameter.

## Phase 6 — Publish

- Polish (audio, feedback), balance pass.
- Submit the cartridge to RIVES.
- Publish the build-in-public devlog.

## Beyond the cartridge (application layer)

Out of scope for this repo, but designed for: a mint that consumes the
**verified** output card from the rollup notice, with commit-reveal against
replay theft and an external seed source against rerolling.