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
- The development environment is set up and documented in
  [`development-environment.md`](development-environment.md): work happens
  inside WSL2, with the Godot original on Windows.
- The cartridge `.sqfs` build is the **only blocked step** — it needs the RIV SDK
  (`rivemu`, `riv-mksqfs`, ...), which is not installed yet (requires `sudo` or
  Docker). Everything else runs natively.

Full plan: [`roadmap.md`](roadmap.md). Build-in-public history:
[`devlog/`](devlog). Background and invariants: [`../AGENTS.md`](../AGENTS.md)
and [`architecture.md`](architecture.md).

## Next up: Phase 2 — the `src/gameplay` battle core + parity

- Port `stats`, `damage`, `enemy`, `player_character`, and `battle_simulation`.
- Fixed-point math; explicit seeded PRNG; no `<riv.h>`.
- **Golden parity fixtures** generated from the Godot headless `BattleSimulation`
  and asserted against the C port.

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
- docs/decisions/0001..0004
- docs/development-environment.md

Antes de propor mudanças:
1. Rode `make test` e `make lint` e confirme que estão verdes. (O build do
   cartucho .sqfs precisa do RIV SDK, que ainda NÃO está instalado — não
   bloqueie trabalho por causa disso.)
2. Resuma em 5-8 linhas seu entendimento da arquitetura em camadas e das
   regras de determinismo. Se algo do contexto estiver inconsistente, aponte.

Objetivo desta sessão: iniciar a FASE 2 — o núcleo de batalha src/gameplay:
- Portar stats, damage, enemy, player_character e battle_simulation para C99 puro.
- Aritmética de ponto fixo para resolução de dano e atributos de combate.
- Toda aleatoriedade explicitamente derivada de PRNG semeado passado pelo chamador.
- Testes de paridade áureos (golden parity fixtures) gerados a partir do
  BattleSimulation headless do Godot.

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
- Fixed-point format representation for damage calculations (e.g., Q16.16 or 1/100 integer scaling) to record as ADR-0005.