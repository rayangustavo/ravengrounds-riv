# 03 — Classes, Races & Enemies

## 1. Playable Races (`rg_race.c`)

Five playable races define the champion's starting identity and early stat/passive inclination:

| Race | ID | Archetype Fantasy | Mechanical Direction (GDD Target) |
| :--- | :--- | :--- | :--- |
| **Halfling** | `halfling` | Shadow Thief | Higher `speed` / `critical_chance`; evasion or crit-oriented racial passive |
| **Dwarf** | `dwarf` | Rockbreaker | Higher `armor` / `hp`; poison/heavy-hit resilience passive |
| **Human** | `human` | Indomitable Flame | Balanced stats; versatility/adaptability passive (e.g., extra shop/draft or all-around bonus) |
| **Elf** | `elf` | Twilight Exile | Higher `total_mp` / `magic_power`; arcane sustain or MP efficiency passive |
| **Orc** | `orc` | Chained Colossal | Higher `physical_power` / `hp`; berserk/low-HP fury passive |

*(Currently in code: races only store `race_id` and portrait/lore; stat modifiers and passives are to be wired into `rg_player.c` / `rg_battle.c`.)*

---

## 2. Classes & Class Traits (`classes.csv`, `rg_traits.c`)

Players start as a **Novice** (0 classes) and draft up to **2 classes** (at Round 3 and Round 6).

### Class Roster (8 Classes)
1. **Warrior** — Frontline physical bruiser *(Note: `HP=500, MP=500` in `classes.csv` must be normalized to match the `100/100` baseline of other classes).*
2. **Witchcraft** — Hexes, DoTs, and dark magic
3. **Mage** — High magic burst & MP pool
4. **Rogue** — High `speed`, `physical_power`, and `critical_chance`
5. **Archer** — Ranged physical precision & crit
6. **Guardian** — High defense, `shield` & mitigation
7. **Druid** — Hybrid sustain/nature magic
8. **Priest** — Support, sustain & anti-debuff

### Class Traits (Synergy Tiers)
Each class defines **tiered trait bonuses** activated by having `N` skills of that class equipped in the player's build (`rg_player_build_class_count`).
- **GDD Requirement:** Traits must **execute in combat** (`rg_battle.c` / `rg_stats.c`), not merely render as UI text in `rg_ui_draw.c`.

---

## 3. Enemies & Boss Climax (`rg_enemy.c`)

- **Standard Rounds (1–11):** Enemies scale with `current_round` using `game_config.csv` baselines, but instead of purely random skills, each enemy rolls a **coherent thematic archetype** (e.g., Physical Bruiser, Arcane Caster, DoT/Hexer, Tank) so builds feel readable and counterable.
- **10th-Win Boss Climax:** When the player is fighting for their 10th win (`rounds_won == 9`), the opponent is a **dedicated Boss encounter** with distinct visual identity, higher stat budget, and a signature rotation.
