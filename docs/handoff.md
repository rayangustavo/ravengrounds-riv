# Handoff

A snapshot for whoever picks up the port next — human or agent: where things
stand, how to start, and a ready-to-paste kickoff prompt.

## Where things stand

- **Phase 0 (scaffolding) is complete.** Repository, license, CI, ADRs 0001–0004,
  the title-screen cartridge and the native test harness all exist and are green.
- **Phase 1 (data layer) is complete.** The balance files (`classes.csv`, `skills.csv`,
  `game_config.csv`) are copied into `assets/data/`. Typed definitions (`rg_class`,
  `rg_skill`, `rg_race`, `rg_config`, `rg_database`) and a pure C99 zero-dependency
  CSV parser exist under `src/core/`. All 6 native test binaries pass with 330 checks
  and 0 failures, including `test_parity` which asserts 1:1 numeric and semantic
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
- The development environment is set up and documented in
  [`development-environment.md`](development-environment.md): work happens
  inside WSL2, with the Godot original on Windows.
- The cartridge `.sqfs` build is the **only blocked step** — it needs the RIV SDK
  (`rivemu`, `riv-mksqfs`, ...), which is not installed yet (requires `sudo` or
  Docker). Everything else runs natively.

Full plan: [`roadmap.md`](roadmap.md). Build-in-public history:
[`devlog/`](devlog). Background and invariants: [`../AGENTS.md`](../AGENTS.md)
and [`architecture.md`](architecture.md).

## Next up: Phase 4 — the UI (`src/ui`)

- Menus, race/class selection, draft, shop and battle, software-rendered at
  240x136 (see ADR-0003).
- `src/ui` is the only other layer allowed to `#include <riv.h>`; it reads state
  and emits intents back to `src/gameplay`, never mutating state directly.
- The remaining unchecked Phase 3 item — plumbing an external seed from RIV game
  parameters into `rg_game_run_start` — lands with the platform wiring in Phase 5.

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
- docs/decisions/0001..0006
- docs/development-environment.md

Antes de propor mudanças:
1. Rode `make test` e `make lint` e confirme que estão verdes. (O build do
   cartucho .sqfs precisa do RIV SDK, que ainda NÃO está instalado — não
   bloqueie trabalho por causa disso.)
2. Resuma em 5-8 linhas seu entendimento da arquitetura em camadas e das
   regras de determinismo. Se algo do contexto estiver inconsistente, aponte.

Objetivo desta sessão: iniciar a FASE 4 — a UI em src/ui:
- Menus, seleção de raça/classe, draft, loja e batalha, renderizados em
  software a 240x136 (ver ADR-0003).
- src/ui lê o estado puro (src/gameplay) e emite intents; nunca muta o estado
  diretamente. É a única camada, além de src/riv, que pode incluir <riv.h>.
- Manter os testes nativos verdes; a lógica de jogo já está coberta por
  fixtures áureos do Godot headless.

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

- Display stays at 240x136 with the default 32-colour palette for now, or moves
  to a custom dark-fantasy palette (ADR-0003 leaves this open).
- Fixed-point format for damage calculations: **decided** as Q16.16 in `int32`
  (see [ADR-0005](decisions/0005-fixed-point-math.md)).