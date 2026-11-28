# AGENTS.md — Guide for AI Coding Agents

Welcome to **RAVENGROUNDS — RIV** (`ravengrounds-riv`). This file is the primary
brief for AI assistants working in this repository. Read it before making
changes.

## 1. What we are building

**RAVENGROUNDS — RIV** (`ravengrounds-riv`) is a dark-fantasy roguelite
auto-battler written in C99 for the **RIV fantasy console** — which runs inside
the **Cartesi Machine**, a deterministic RISC-V Linux, and can be verified
on-chain through **Cartesi Rollups**.

- The **same binary** plays locally in the browser (WASM) and re-runs on-chain
  to **verify** a recorded replay.
- Therefore a run must be a **pure function of `(seed, inputs, frame)`**.
- The verified result is the **output card** (JSON) written to `riv->outcard` —
  see `docs/decisions/0004-output-card-contract.md`. It is the payload for a
  future NFT mint.
- **No backend/server**: everything runs locally and is re-simulated
  deterministically.

Full rationale: `docs/architecture.md`. Delivery plan: `docs/roadmap.md`.

## 2. Balance & data

Balance data lives in `assets/data/` (`classes.csv`, `skills.csv`,
`game_config.csv`) and is packed into the cartridge by the `Makefile`.

## 3. Environment

- Development happens inside **WSL2 Ubuntu** (native ext4), because the RIV
  toolchain is Linux-only. See `docs/development-environment.md`.
- The pure layers (`src/core`, `src/gameplay`) build and test on any host with
  a C compiler — that is where almost all work happens.
- Building the actual cartridge requires the **RIV SDK** (`rivemu`,
  `riv-mksqfs`, `riv-opt-flags`, `riv-strip`), which is **not installed yet**
  (needs `sudo`/Docker). Do not block pure-layer work on it.

## 4. Architecture — strict layers

```
        src/ui          presentation: menus, draft, shop, battle
          │             (libriv software rendering; reads state, emits intents)
          ▼
        src/riv         platform: main loop, input, seeded RNG, output card
          │
          ▼
     src/gameplay       pure rules: stats, damage, battle, shop, armour, run
          │
          ▼
       src/core         pure data: CSV parsing, typed definitions, config
```

Dependencies point **strictly downward**; a layer may only call the layer
directly below it.

- **`src/core`** — data. Pure C99, **no `riv.h`**.
- **`src/gameplay`** — rules. Pure C99, **no `riv.h`**, no I/O.
- **`src/riv`** — platform. Owns `riv_present`, input decoding, the seeded PRNG
  used to derive run seeds, and the output card. Only this layer and `src/ui`
  may `#include <riv.h>`.
- **`src/ui`** — presentation. Reads state, never mutates it directly; player
  actions become intents fed back to `src/gameplay`.

## 5. Determinism — the core invariant

- Randomness **only** through an explicit seeded PRNG passed in by the caller.
  Never call `riv_rand()` from `src/core` or `src/gameplay`.
- **No floating point** in resolved outcomes (damage, crits, rolls) — use
  fixed-point integers. Floats may appear only in non-gameplay cosmetics.
- **No wall-clock time**, no environment access, no `rand()`, no use of
  uninitialised memory.
- Allocation only at load time; fixed-size buffers inside the frame loop.
- **Presentation effects are frame-stamped state**, written on the update path
  and only read by the renderer (`src/ui/rg_ui_fx.[ch]`, ADR-0008). Never read a
  clock inside `rg_ui_draw.c`, and never let an effect reach the output card:
  it may change how a run *looks*, never what it *was*.

If a change can alter a run's outcome, it must be reconstructible from
`(seed, inputs)`.

## 6. Build, test, lint (day-to-day)

```sh
make test      # native unit tests (host toolchain, no RIV SDK) — run constantly
make lint      # syntax-check cartridge sources against the pinned libriv header
make format    # clang-format the sources
make build     # build ravengrounds.sqfs (requires the RIV SDK)
make run       # play it
make record    # play + record ravengrounds.rivlog + .outcard
make replay    # re-simulate the replay (must match the outcard)
```

- `make lint` fetches the **pinned** `riv.h` into `.riv/` (gitignored).
- Formatting uses **clang-format 23.1.3** — the exact version CI enforces
  (`pip install "clang-format==23.1.3"`).

**Definition of done for a change:** `make test` passes, `make lint` is clean,
and `make format` leaves no diff.

## 7. Conventions

- **Commits:** [Conventional Commits](https://www.conventionalcommits.org/),
  granular (one logical change each), imperative subject ≤ ~72 characters.

  ```
  feat(core): parse skill effects DSL
  fix(core): skip '#' comment rows in the CSV parser
  test(gameplay): add warrior round-1 battle test
  docs(decisions): record ADR-0005 on fixed-point math
  ```

- **Authorship:** When the repository owner (`Rayan Lima <rayangustavo@id.uff.br>`)
  writes the code, they are the `Author`. When AI (Antigravity / Gemini) writes
  the code, set `Author` to `Antigravity (Gemini) <noreply@google.com>`.
- **Gitflow & GitHub PRs (mandatory — follow automatically without being asked):**
  - Check `git branch --show-current` before committing or starting work.
  - **Never** commit directly to `main` or `develop`.
  - Branch `feature/<name>`, `fix/<name>`, or `docs/<name>` from `develop`
    (after `git pull`), commit there, push the branch (`git push -u origin
    <branch>`), and **open a Pull Request (PR) to `develop` on GitHub** — do
    **not** merge locally into `develop` unless explicitly asked.
  - Merge ephemeral branches (`feature/*`, `fix/*`, `docs/*`) into `develop`
    using **"Squash and merge"** (keeps `develop` linear and clean — one
    commit per PR — while preserving the PR thread and commit history publicly
    on GitHub), then sync local `develop` (`git checkout develop && git pull`)
    and delete the local branch.
  - `release/<version>`: branch from `develop`, open PR into `main` (tag,
    merged with **"Create a merge commit"**) and `develop`.
  - `hotfix/<name>`: branch from `main`, open PR into `main` (tag, merged with
    **"Create a merge commit"**) and `develop`.

- **C style:** `.clang-format` (LLVM base, 4-space indent, 100 columns).
  Header guards `RG_<MODULE>_H`.
- **Naming:** public symbols prefixed `rg_`; one `.h`/`.c` pair per module in
  `src/core` and `src/gameplay`.
- **Tests:** `tests/test_*.c`, compiled by `tests/Makefile`, using the tiny
  framework in `tests/rg_test.h` (`RG_CHECK`, `RG_CHECK_EQ_INT`,
  `RG_CHECK_STR_EQ`, `RG_RUN`, `rg_test_report`).
- **Output card** (`riv->outcard`): written only from deterministic state;
  fields are added, never repurposed (see ADR-0004).
- **Engineering Principles (C99, SOLID & Game Architecture):**
  - **SOLID in C:** Single Responsibility per module (`rg_*.[ch]`); Open/Closed via data-driven balance CSVs; Interface Segregation via granular, focused headers; Dependency Inversion via pure data models without platform bindings.
  - **Memory & Safety:** Const-correctness on read-only pointers; bounded buffer operations (`snprintf`, `strncpy` with null-termination guarantees); defensive bounds checks; zero heap allocation during the frame loop.
  - **Game Architecture:** Data-driven game balance; deterministic simulation decoupled from presentation; player actions dispatched as intents.

## 8. Roadmap / where we are

Phase 0 (scaffolding) and Phase 1 (the `src/core` data layer: a CSV parser for
the three balance files, typed definitions, native unit tests) are done.
**Phase 2 — the `src/gameplay` battle core — is also done**: fixed-point math,
the seeded PCG32 PRNG, armour/stats/status/damage, the player and enemy
entities and the battle simulation. **Phase 3 — the full run — is done too**:
the skill pool, the shop, armour choice rolls and the seeded `rg_game_run`
(lifecycle, class drafts, armour rewards and economy; see
`docs/decisions/0006-run-determinism.md`). **Phase 4 — the UI — is
functionally complete**: the pure screen kernels in `src/ui` (menu, race select,
shop, battle, class draft) and the thin libriv renderer, driven by the
`src/riv/rg_app` controller; a run is playable start to finish (see
`docs/decisions/0007-ui-architecture.md`). **Presentation feedback is in**: the
screens animate (cursors, gauges, floating damage, screen transitions) through
frame-stamped effects that provably never reach the outcard
(`docs/decisions/0008-presentation-effects.md`). **Phase 5 (output card &
external seed) is complete**: the output card writes the full ADR-0004 schema
and the run seed arrives via `riv->incard`. Only art re-quantisation (Phase 4)
and Phase 6 polish/publish remain. See `docs/roadmap.md`; for the current state
and a ready-to-paste session kickoff prompt, see `docs/handoff.md`.

Data shape notes (important for the parser):

- The CSVs begin with a **commented header line** (`# id,class_name,...`) — the
  parser must treat `#` lines as comments.
- `classes.csv` columns:
  `id,class_name,HP,MP,physical_power,magic_power,armor,magic_resistance,critical_chance,speed,initial_skill,art_x,art_y`
- `skills.csv` columns:
  `id,name,physical,magic,mp,damage_type,rank,level,art16_x,art16_y,art_x,art_y,desc_0,desc_1,desc_2,description_text,number_of_instances,effects,class_id`
- `game_config.csv` is a `key,value` dictionary.
- Numeric values are decimal strings (e.g. `500.0`); `effects` is a small DSL
  (e.g. `self:shield:25;target:weak:1`).

## 9. Regression & golden fixtures

Golden fixtures under `tests/fixtures/` serve as **regression baselines** for
core mechanics. New or updated rules and balance changes are tested directly in
C under `tests/test_*.c`. Keep fixtures small, seeded and deterministic.

## 10. Gotchas

- `src/core` and `src/gameplay` must **never** `#include <riv.h>` — it breaks
  native tests and the layering.
- libriv tracks **only the gamepad key codes** by default, so a cartridge must
  declare every key it reads in `riv->tracked_keys` (see `rg_ui_app_track_keys`).
  An undeclared keyboard key is never written to `riv->keys`: with no gamepad
  the emulator rewrites it to its gamepad alias, and with one attached it is
  dropped. The symptom is a key that "does nothing" while the title's any-key
  still fires.
- **Balance data in the cartridge:** `riv-mksqfs` *strips host directories* while
  packing, so the CSVs land at the cartridge root (`/cartridge/*.csv`) even
  though the repo keeps them under `assets/data/`, and the executable runs with
  the cartridge as its working directory. It also *preserves host permissions*
  and the cartridge runs unprivileged, so a mode-restricted source file (e.g.
  `0600`, which a host `umask 077` produces) stays unreadable inside the image —
  the Makefile normalises the modes before packing for exactly this reason. A
  load failure is **silent**: `rg_database` substitutes built-in fallback classes
  and no skills, so the symptom is an empty shop and a skill-less run, not an
  error.
- Plain C99 only.
- The cartridge build is the only step that needs the SDK; never block
  pure-layer work on it.
- `.riv/` and `/riv/` are gitignored toolchain artifacts — do not commit them.
- Build artifacts (`*.sqfs`, `*.elf`, `*.rivlog`, `*.outcard`, and the compiled
  `tests/test_*` binaries) are gitignored.
