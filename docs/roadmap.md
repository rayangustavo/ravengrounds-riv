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

## Phase 3 — Full run (`src/gameplay`)

- Port `skill_pool`, `skill_shop`, `armor_generator`, `game_run`.
- Draft, shop, equipment and economy.
- Run RNG seeded from RIV game parameters.

## Phase 4 — UI (`src/ui`)

- Menus, race/class selection, draft, shop and battle, software-rendered at
  240x136 (see ADR-0003).
- Reuse the dark-fantasy palette/art direction, re-quantised.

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