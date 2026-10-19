# Handoff

A snapshot for whoever picks up the port next — human or agent: where things
stand, how to start, and a ready-to-paste kickoff prompt.

## Where things stand

- **Phase 0 (scaffolding) is complete.** Repository, license, CI, ADRs 0001–0004,
  the title-screen cartridge and the native test harness all exist and are green.
- **Phase 1 (data layer) is complete.** The balance files (`classes.csv`, `skills.csv`,
  `game_config.csv`) are copied into `assets/data/`. Typed definitions (`rg_class`,
  `rg_skill`, `rg_race`, `rg_config`, `rg_database`) and a pure C99 zero-dependency
  CSV parser exist under `src/core/`. The parser tests pass with 0 failures,
  including `test_parity` which asserts 1:1 numeric and semantic
  equivalence with the original Godot balance data.
- **Phase 2 (battle core) is complete.** `src/gameplay/` holds the fixed-point
  math (`rg_fixed`), the Godot-compatible PCG32 PRNG (`rg_rng`), armour and the
  procedural generator (`rg_armor`, `rg_armor_gen`), combat stats (`rg_stats`),
  the status container (`rg_status`), damage (`rg_damage`), the player and enemy
  entities (`rg_player`, `rg_enemy`) and the battle simulation (`rg_battle`).
  Golden fixtures generated from the headless Godot `BattleSimulation` are
  replayed by the native tests and match 1:1 (see `tests/fixtures/`).
- **Phase 3 (full run) is complete.** `src/gameplay/` also holds the skill pool
  (`rg_skill_pool`), the shop (`rg_skill_shop`), armour choice rolls
  (`rg_armor_gen_roll_choices`) and the run itself (`rg_game_run`) — lifecycle,
  class drafts, armour rewards and economy — with an explicitly seeded RNG
  (see [ADR-0006](decisions/0006-run-determinism.md)). Each piece is anchored by
  a golden fixture from the headless Godot (`skill_pool.csv`, `skill_shop.csv`,
  `armor_choices.csv`, `game_run.csv`, `randf.csv`).
- **Phase 4 (UI) is functionally complete**, and the dark-fantasy art
  direction has been built on top of it. `src/ui/` holds the pure screen kernels
  (`rg_ui_menu`, `rg_ui_race_select`, `rg_ui_shop`, `rg_ui_battle`,
  `rg_ui_class_draft`, plus `rg_ui_nav`/`rg_ui_text`) and the single libriv
  renderer (`rg_ui_draw`); `src/riv/rg_app` drives the phase machine, decodes
  input and applies the kernels' intents to `src/gameplay` (see
  [ADR-0007](decisions/0007-ui-architecture.md)). A run is playable start to
  finish: menu → race → shop → battle → class draft → … → game over.
- **Art direction (the last Phase 4 item) is wired.** The cartridge runs on its
  own 30-colour palette instead of the libriv defaults
  (`tools/rg_palette.py` → `assets/art/palette.png`, loaded by
  `riv_load_palette`), each screen starts from a painted full-screen backdrop
  (`assets/art/bg_*.png`) and every UI string carries a drop shadow. The
  contracts — palette indices, cell maps, backdrop list — live in
  [`art-manifest.md`](art-manifest.md).
- **The art is reviewed through the emulator, as text.** `rivemu -no-window
  -cartridge=ravengrounds.sqfs -stop-frame=N -save-screenshot=shot.png` plus the
  `tools/screenshot_ascii.py` (block map, palette legend) and
  `tools/preview_luma.py` (grey ramp) readers is how the art is judged;
  `make devbuild` (writes `ravengrounds-dev.sqfs`, an autopiloted cartridge kept
  separate from the real one) walks the screens unattended so a screenshot can
  be taken of each.
- **Presentation feedback is in (ADR-0008).** The screens are no longer static:
  cursors slide and lean, gauges drain behind a lagging "chip" of lost HP,
  damage floats up off a struck portrait, a turn that drew blood hazes the whole
  screen for a frame, and a screen change is a curtain rather than a cut. All of
  it is frame-stamped state in the pure kernels (`src/ui/rg_ui_fx.[ch]`,
  `tests/test_ui_fx.c`, `tests/test_ui_fx_stamps.c`), advanced on the update
  path and only read by the renderer. Two guards keep it honest: a
  presentation-only change leaves the outcard byte-identical, and an
  input-behaviour change must still give two runs with the same inputs the same
  outcard — both are `tools/outcard_guard.sh`. Input itself gained direction
  repeat (`riv_is_key_repeat_press`; confirm actions stay edge-only) and an
  8-frame lock that pairs with the curtain so a held key cannot punch through a
  transition.
- **Phase 5 (output card & external seed) is complete.** The output card now
  carries the full [ADR-0004](decisions/0004-output-card-contract.md) schema —
  `run` (seed, class, race, final round, result) and `build` (skills,
  equipment) — written by the pure `src/core/rg_outcard` and mapped from
  gameplay state by `rg_ui_app_format_outcard`. The run seed is read from the
  RIV **input card** (`riv->incard`) via `src/core/rg_run_seed` and fed into
  `rg_game_run_start`.
  > **Correction to earlier notes:** the seed does *not* come from a
  > `riv->game_parameters` field — libriv has no such field (checked against
  > the pinned header, upstream `main` and the v0.3-rc tags). The input card is
  > the right channel anyway: it is what a replay re-submits, so it is the only
  > external input that survives on-chain verification.
- The native suite is green: **27 test binaries, 14,925 checks, 0 failures**
  (`make test`), `make lint` is clean and `make format` leaves no diff.
- The development environment is set up and documented in
  [`development-environment.md`](development-environment.md): work happens
  inside WSL2, with the Godot original on Windows.
- **The cartridge now builds and runs.** The RIV SDK was installed from the
  upstream prebuilt release (`rivemu` + `rivos-sdk.ext2`, no `sudo` or Docker
  needed); see [`development-environment.md`](development-environment.md).
  `make build` produces `ravengrounds.sqfs`, which boots, reaches the menu and
  exits cleanly in the emulator.
- **Determinism is verified on the RISC-V target, not only the host.** Two
  headless runs of the same build and entropy yield an identical output-card
  sha256 *and* an identical machine root hash (`rivemu -print-final-hash`). The
  external seed from the input card was exercised the same way: the machine
  hash changes with the seed and repeats exactly when it is held constant.
- **Still unverified: the combat path on RISC-V.** The above covers boot, menu
  and seed handling at fixed frames; exercising a battle needs a recorded input
  log (`make record`, or a synthetic one), because the game must first be
  driven past the menu.
- A local **balance dashboard** lives in [`tools/dashboard`](dashboard.md)
  (`make dashboard`): it edits the balance CSVs, rebuilds and runs fixed-seed
  headless simulations. It is a development tool — edits are packed into the
  `.sqfs` at build time and never injected while the game runs, so it cannot
  affect determinism.

Full plan: [`roadmap.md`](roadmap.md). Build-in-public history:
[`devlog/`](devlog). Background and invariants: [`../AGENTS.md`](../AGENTS.md)
and [`architecture.md`](architecture.md).

## Next up: Phase 6 — publish

- Remaining Phase 4 polish: re-quantise the dark-fantasy art direction into the
  renderer (functional text/rect UI today).
- Polish (audio, feedback) and a balance pass.
- Submit the built cartridge to RIVES.
- Beyond the cartridge: a mint that consumes the verified output card from the
  rollup notice (design notes in [`roadmap.md`](roadmap.md)).

Phase 5 is done; [`roadmap.md`](roadmap.md) records what landed and why the
seed rides the input card rather than a game-parameters field.

## How to start

```sh
cd ~/ravengrounds-riv
opencode
```

OpenCode reads `AGENTS.md` automatically, so the session starts aware of the
architecture and the rules. Then paste the kickoff prompt below.

## Kickoff prompt

```text
Você está no repositório ravengrounds-riv (cwd: <repo-root>):
o port em C99 do jogo Godot RAVENGROUNDS para a fantasy console RIV (Cartesi
Rollups, verificável on-chain). O original em Godot está em
<reference-godot-project> e é a fonte-de-verdade de regras e balanceamento.

Contexto a ler ANTES de qualquer coisa:
- AGENTS.md (brief principal)
- docs/architecture.md e docs/roadmap.md
- docs/decisions/0001..0007
- docs/development-environment.md

Antes de propor mudanças:
1. Rode `make test` e `make lint` e confirme que estão verdes. O RIV SDK JÁ
   está instalado (`make build` gera ravengrounds.sqfs) e o determinismo já foi
   verificado no RISC-V; o que falta é exercitar o caminho de combate com um
   replay gravado.
2. Resuma em 5-8 linhas seu entendimento da arquitetura em camadas e das
   regras de determinismo. Se algo do contexto estiver inconsistente, aponte.

Objetivo desta sessão: a FASE 6 — publicação e polimento:
- Re-quantizar a direção de arte dark-fantasy no renderer de src/ui (único
  item restante da Fase 4; o resto da UI está funcional).
- Polimento (áudio, feedback) e passada de balanceamento.
- Exercitar o caminho de combate no RISC-V com um replay gravado (`make
  record`, ou um input log sintético): é o único ponto de determinismo ainda
  não verificado.
- Usar o dashboard de balance (`make dashboard`) para iterar em números e
  validar jogando.
- Submeter à RIVES.

Contexto da Fase 5, já CONCLUÍDA (não refazer):
- O output card já escreve o schema completo da ADR-0004 (seções run e build)
  via src/core/rg_outcard, mapeado do estado de gameplay por
  rg_ui_app_format_outcard.
- O seed externo já entra pelo INPUT CARD (riv->incard) via src/core/rg_run_seed
  e chega em rg_game_run_start. ATENÇÃO: NÃO existe campo riv->game_parameters
  no libriv (verificado no header pinado, no upstream main e nas tags v0.3-rc);
  o input card é o canal correto porque é o que um replay re-submete.

Restrições inegociáveis:
- src/core e src/gameplay são C99 puro e NUNCA incluem <riv.h>.
- Sem ponto flutuante em resultados resolvidos; sem tempo de parede; sem rand()
  global — toda aleatoriedade via PRNG semeado passado pelo chamador.
- Commits convencionais e granulares; formate com clang-format 23.1.3 (make format).
- Não edite <reference-godot-project> sem eu pedir.

Comece propondo um plano curto (arquivos, structs, casos de teste) e aguarde meu
OK antes de escrever código.
```

## Ground rules recap

- `src/core` and `src/gameplay`: pure C99, **never** `#include <riv.h>`.
- No floating point in resolved outcomes; no wall-clock; no global `rand()` —
  randomness only through an explicit, seeded PRNG passed by the caller.
- Conventional, granular commits; format with `clang-format` 23.1.3.
- Do not edit `<reference-godot-project>` unless explicitly asked.

## Open decisions to confirm

- Display stays at 240x136 (ADR-0003). The palette is **decided and in use for
  v1**: a custom 30-colour dark-fantasy ramp occupies indices 2..31, authored
  art is snapped to it offline by `tools/quantize.py`, and `src/ui/rg_ui_draw.c`
  maps the semantic colour roles onto specific indices (`RG_UI_PAL_*`). See
  [`art-manifest.md`](art-manifest.md).
- Fixed-point format for damage calculations: **decided** as Q16.16 in `int32`
  (see [ADR-0005](decisions/0005-fixed-point-math.md)).