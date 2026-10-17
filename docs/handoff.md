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
- **Phase 4 (UI) is functionally complete.** `src/ui/` holds the pure screen
  kernels (`rg_ui_menu`, `rg_ui_race_select`, `rg_ui_shop`, `rg_ui_battle`,
  `rg_ui_class_draft`, plus `rg_ui_nav`/`rg_ui_text`) and the single libriv
  renderer (`rg_ui_draw`); `src/riv/rg_app` drives the phase machine, decodes
  input and applies the kernels' intents to `src/gameplay` (see
  [ADR-0007](decisions/0007-ui-architecture.md)). A run is playable start to
  finish: menu → race → shop → battle → class draft → … → game over. The only
  Phase 4 item left is re-quantising the dark-fantasy art direction.
- The native suite is green: **25 test binaries, 14,818 checks, 0 failures**
  (`make test`), `make lint` is clean and `make format` leaves no diff.
- The development environment is set up and documented in
  [`development-environment.md`](development-environment.md): work happens
  inside WSL2, with the Godot original on Windows.
- The cartridge `.sqfs` build is the **only blocked step** — it needs the RIV SDK
  (`rivemu`, `riv-mksqfs`, ...), which is not installed yet (requires `sudo` or
  Docker). Everything else runs natively.

Full plan: [`roadmap.md`](roadmap.md). Build-in-public history:
[`devlog/`](devlog). Background and invariants: [`../AGENTS.md`](../AGENTS.md)
and [`architecture.md`](architecture.md).

## Next up: Phase 5 — output card & game parameters

- Finalise the output card schema (see [ADR-0004](decisions/0004-output-card-contract.md))
  as the NFT payload; the card is currently written from the active screen only.
- Plumb an external initial seed from RIV game parameters (`riv->game_parameters`)
  into `rg_game_run_start`, completing the last unchecked Phase 3 item.
- Remaining Phase 4 polish: re-quantise the dark-fantasy art direction into the
  renderer (functional text/rect UI today).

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
1. Rode `make test` e `make lint` e confirme que estão verdes. (O build do
   cartucho .sqfs precisa do RIV SDK, que ainda NÃO está instalado — não
   bloqueie trabalho por causa disso.)
2. Resuma em 5-8 linhas seu entendimento da arquitetura em camadas e das
   regras de determinismo. Se algo do contexto estiver inconsistente, aponte.

Objetivo desta sessão: iniciar a FASE 5 — output card e game parameters:
- Finalizar o schema do output card (ver ADR-0004) como payload do NFT.
- Expor um seed inicial externo como game parameter do RIV e ligá-lo em
  rg_game_run_start (último item pendente da Fase 3).
- A Fase 4 (UI) está funcionalmente completa; resta apenas re-quantizar a
  direção de arte em src/ui.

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

- Display stays at 240x136 (ADR-0003). The palette is **decided for v1**: screens
  use semantic colour roles mapped onto the default 32-colour palette by RGB (see
  [ADR-0007](decisions/0007-ui-architecture.md)); a custom dark-fantasy
  re-quantisation is the remaining Phase 4 polish.
- Fixed-point format for damage calculations: **decided** as Q16.16 in `int32`
  (see [ADR-0005](decisions/0005-fixed-point-math.md)).