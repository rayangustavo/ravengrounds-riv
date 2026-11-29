# Gap Analysis — GDD vs. Current Implementation

Living matrix tracking every mechanic, rule, and system as the GDD is built.

## Legend

- `[KEEP]` — Implemented in codebase and aligned with GDD.
- `[IMPROVE]` — Implemented, but rules, balance, or UX need evolution.
- `[ADD]` — Required by GDD, not yet implemented.
- `[REMOVE]` — Currently present in code/data, cut or replaced by GDD.

---

## 00 — Overview & Platform

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| Deterministic `(seed, inputs, frame)` loop | `[KEEP]` | Pure `src/core` + `src/gameplay` with PCG32 PRNG and `riv->incard` seed | Maintain strict determinism invariant | P0 |
| Canonical Output Card (`run` + `build`) | `[IMPROVE]` | `rg_outcard.h` writes `seed`, `class_name`, `race_id`, `final_round`, `result`, `skill_ids`, `equipment_ids` | Evaluate adding score/tiebreaker or combat stats if needed for RIVES leaderboards/async PvP | P1 |
| Dark-fantasy 240×136 presentation | `[IMPROVE]` | Functional software renderer in `src/ui/rg_ui_draw.c` | Re-quantise dark-fantasy art direction (tracked in Roadmap Phase 4) | P1 |

---

*(Subsequent sections will be added as Chapters 02–05 are completed.)*

## 01 — Core Loop & Run Structure

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| 10 wins / 3 lives run format | `[KEEP]` | `RG_GAME_RUN_TARGET_WINS = 10`, `RG_GAME_RUN_START_LIVES = 3` in `rg_game_run.h` | Keep exact format | P0 |
| High-stakes defeat (no level-up, no armor) | `[KEEP]` | `rg_game_run_on_battle_lost` decrements `lives`, increments `current_round`, skips level-up & armor | Keep exact rule | P0 |
| Class Drafts at Round 3 & Round 6 (with 50% cast-affinity) | `[KEEP]` | `rg_game_run_should_draft_class` & `rg_game_run_roll_class_draft_choices` | Keep exact rule | P0 |
| SP reset per round (`shop_start_sp = 10`) | `[KEEP]` | `run->shop.skill_points = run->config->shop_start_sp` on win/loss | Keep reset-per-round rule | P0 |
| Novice starting SP in Round 1 | `[IMPROVE]` | `rg_game_run_start_novice` gives **25 starting SP** in Round 1 (`rg_game_run.h` / `.c`) | Change Round 1 Novice starting SP from `25` to **`10`** (`shop_start_sp`) | P0 |
| Boss Climax on 10th-win encounter | `[ADD]` | `rg_enemy_create` scales linearly by `current_round` with no special Boss on `rounds_won == 9` | Add Boss encounter / identity & scaling for the 10th-win climax | P1 |

## 02 — Combat & Stats

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| Fixed-point damage & mitigation formula | `[KEEP]` | `rg_damage_calculate` with `1.2×` affinity, `defense_divisor = 100`, Weak/Vulnerable | Keep core formula | P0 |
| Skip action on insufficient MP | `[KEEP]` | `rg_combatant_action` returns early when `skill->mp_cost > actor->stats->mp` | Keep as punishment for overly expensive rotations | P0 |
| Deterministic Critical Hits (`critical_chance`) | `[ADD]` | `critical_chance` exists in `rg_stats_t`, `classes.csv`, `rg_armor.h` but is **never rolled** in battle | Roll deterministic crit (`min(crit, 75%)`, `1.5×` multiplier before shield) using seeded RNG | P0 |
| MP-0 Fatigue & Turn-Limit Tiebreaker | `[ADD]` | No fatigue when MP hits 0; no HP tiebreaker at turn limit | Add escalating Fatigue damage when `mp == 0`; add turn limit (e.g. 30) where higher HP wins | P0 |
| Positional & Conditional Skill Effects Overhaul | `[IMPROVE]` | 6 flat statuses (`burn`, `bleed`, `poison`, `shield`, `vulnerable`, `weak`) | Rework effects around rotation slot position & conditional triggers (e.g., slot-2 bonus) — dedicated spec | P1 |

## 03 — Classes, Races & Enemies

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| 5 Races (`halfling`, `dwarf`, `human`, `elf`, `orc`) | `[IMPROVE]` | Defined in `rg_race.c` with lore/portraits, but **no stat/passive effects** in gameplay | Add starting stat modifiers + 1 racial passive per race in `rg_player.c` / `rg_battle.c` | P1 |
| 8 Classes in `classes.csv` | `[IMPROVE]` | `Warrior` has `HP=500, MP=500` while all other 7 classes have `100/100` | Normalize `Warrior` HP/MP in `classes.csv` to the common baseline | P0 |
| Class Traits (`rg_traits.c`) | `[ADD]` | Trait tiers exist and display in UI (`rg_ui_draw.c`), **not applied in combat** | Wire trait tier bonuses into `rg_battle.c` / `rg_stats.c` | P0 |
| Enemy Archetypes | `[IMPROVE]` | `rg_enemy_create` picks random skills from DB | Group enemy skill selection into coherent thematic archetypes | P1 |
| 10th-Win Boss Encounter | `[ADD]` | No special boss logic | Add dedicated Boss encounter for `rounds_won == 9` | P1 |

## 04 — Skills, Shop & Economy

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| Shop costs (`10` SP, `3` buy, `1` refresh, `1` sell) & 3-into-1 merge | `[KEEP]` | Implemented in `rg_skill_shop.c` & `game_config.csv` | Keep base costs and 3-into-1 merge | P0 |
| Upgraded skill sell value (`2 SP`) | `[IMPROVE]` | `rg_skill_shop_sell` always grants `shop_sell_gain` (`1 SP`) | Grant **`2 SP`** when selling an upgraded/merged skill (`level >= 2`) | P1 |
| Shop Offer Freeze / Lock | `[ADD]` | Unbought offers always return to pool at round end | Add per-slot Freeze/Lock toggle in `rg_skill_shop` + UI | P0 |
| Skill catalog depth (`skills.csv`) | `[IMPROVE]` | Only 16 skills total (~2 per class) | Expand to **3–4 skills/class (24–32+)** near-term (5–6/class long-term) | P1 |
| Armor / Equipment (6 slots, 1-of-3 post-win) | `[IMPROVE]` | Stat bonuses work; `art_index` & rarity/tier presentation are minimal | Keep stat-stick role; add clear tier/rarity signaling in UI | P2 |

## 05 — UX, Presentation & Audio

| Item | Status | Current State in Code | GDD Target / Action Needed | Priority |
| :--- | :--- | :--- | :--- | :--- |
| Frame-stamped FX (`rg_ui_fx`) & `riv_waveform` audio | `[KEEP]` | Pure deterministic FX & 36+ SFX implemented | Keep ADR-0008 determinism invariant | P0 |
| Tactical UI for new GDD mechanics | `[ADD]` | No Freeze badge, Fatigue warning, Crit popup wiring, or Boss framing | Add 240×136 HUD/UI indicators for Freeze, Fatigue, Crit, and Boss Climax | P1 |
| Dark-fantasy art re-quantisation (`src/ui`) | `[IMPROVE]` | Tracked as open item in Roadmap Phase 4 | Complete dark-fantasy re-quantisation pass in `rg_ui_draw.c` | P1 |
| Armor sprite variants (`art_index`) | `[IMPROVE]` | `rg_armor_t.art_index` exists but is unused by current UI | Render per-item armor icons from `equipment16.png` | P2 |

---

## Prioritized Spec Backlog (Next Steps)

| Priority | Candidate Spec (`.agents/specs/`) | Covers Gap Items |
| :--- | :--- | :--- |
| **P0** | `combat-crit-and-fatigue` | Deterministic Critical Hits (`critical_chance`), MP-0 Fatigue, Turn-Limit HP Tiebreaker |
| **P0** | `novice-start-and-warrior-balance` | Round 1 Novice SP `25 → 10`, `classes.csv` Warrior `HP/MP` normalization |
| **P0** | `class-traits-combat-wiring` | Activate `rg_traits` tier bonuses in `rg_battle` / `rg_stats` |
| **P0** | `shop-freeze-and-sell-scaling` | Shop Offer Freeze/Lock + `2 SP` sell value for merged skills |
| **P1** | `positional-skill-effects-overhaul` | Redesign skill effects around rotation slot position & conditional triggers + expand `skills.csv` (24–32+ skills) |
| **P1** | `racial-passives-and-stats` | Give `halfling`, `dwarf`, `human`, `elf`, `orc` real stat modifiers & passives |
| **P1** | `enemy-archetypes-and-boss-climax` | Coherent enemy archetypes + 10th-win Boss encounter & framing |
| **P1** | `ui-tactical-readability-and-art` | Freeze/Fatigue/Crit UI indicators + dark-fantasy re-quantisation |
| **P2** | `armor-rarity-and-icons` | Armor tier/rarity signaling + `art_index` rendering |
