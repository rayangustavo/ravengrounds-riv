# 00 — Game Overview & Design Pillars

> **RAVENGROUNDS — RIV** is a verifiable dark-fantasy roguelite auto-battler built in C99 for the [RIV](https://github.com/rives-io/riv) fantasy console and [Cartesi Rollups](https://cartesi.io).

## 1. High Concept

You are a **tactical arena strategist** forging a champion from a humble Novice into a specialized contender across a short, high-stakes run (**~5–10 minutes, 10–12 rounds**). Between auto-resolved battles, you draft classes, manage a rotating skill shop, merge skills into stronger tiers, and choose armor rewards. Every run is a pure, deterministic function of `(seed, inputs, frame)` — playable locally in the browser (WASM) and verifiable on-chain via replay, producing a canonical **Output Card** (`riv->outcard`) that captures the final build for tournaments, leaderboards, and future asynchronous PvP or NFT minting.

---

## 2. Design Pillars

1. **Tactical Buildcrafting under Draft & Shop RNG**
   - Every decision happens between fights: what to buy, when to refresh, which 3 copies to merge, and which class/armor pivot fits the current run.
   - RNG creates variety, never helplessness — economy management and smart pivots reward skill.

2. **Fast & Readable Auto-Combat**
   - Once battle begins, the build plays out automatically. Victory or defeat must be immediately legible through clear turn order, stat interactions, status icons, and snappy hit/damage feedback.

3. **Deterministic Competitive Integrity (RIVES / Outcard)**
   - Zero trusted servers: the same C99 binary executes locally and on Cartesi RISC-V to verify replays.
   - Seeded runs (`riv->incard`) and canonical build snapshots (`riv->outcard`) enable fair seeded tournaments, anti-reroll verification, and verifiable build provenance.

4. **Deep Class, Race & Skill Synergies**
   - Races, class drafts, traits, armor pieces, and skill effects (buffs, debuffs, shields, status stacks) must interlock so that distinct archetypes (e.g., burst, sustain/shield, crit, DoT/status, magic vs. physical) feel meaningfully different and rewarding to assemble.

---

## 3. Target Experience & Platform Constraints

| Dimension | Target / Constraint |
| :--- | :--- |
| **Session Length** | ~5–10 minutes per run (10–12 rounds) |
| **Genre** | Dark-fantasy roguelite auto-battler |
| **Display** | 240×136 software-rendered pixel art ([ADR-0003](../decisions/0003-display-target.md)) |
| **Performance Budget** | ~100 MHz RISC-V Cartesi Machine; fixed-point gameplay math, zero frame-loop heap allocations |
| **Determinism** | Pure `(seed, inputs, frame)` function; explicit seeded PCG32 PRNG; no wall-clock or `riv_rand()` in gameplay |
| **Output Contract** | JSON `outcard` (`run` + `build`: `skill_ids`, `equipment_ids`, `final_round`, `result`) ([ADR-0004](../decisions/0004-output-card-contract.md)) |

---

## 4. Document Map

- [01 — Core Loop & Run Structure](01-core-loop.md)
- [02 — Combat & Stats](02-combat-and-stats.md)
- [03 — Classes, Races & Enemies](03-classes-races-enemies.md)
- [04 — Skills & Economy](04-skills-and-economy.md)
- [05 — UX, Presentation & Audio](05-ux-presentation-audio.md)
- [Gap Analysis](gap-analysis.md)
