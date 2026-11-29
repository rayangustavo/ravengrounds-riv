# 02 — Combat & Stats

## 1. Combatant Attributes (`rg_stats_t`)

| Attribute | Role |
| :--- | :--- |
| `hp` / `total_hp` | Current and maximum health. Battle ends when either drops to `<= 0`. |
| `mp` / `total_mp` | Current and maximum mana, spent per skill cast (`skill.mp_cost`). |
| `physical_power` | Scales physical skill percentage (`skill.physical`). |
| `magic_power` | Scales magic skill percentage (`skill.magic`). |
| `armor` | Mitigates incoming physical damage (`defense_divisor = 100`). |
| `magic_resistance` | Mitigates incoming magic damage (`defense_divisor = 100`). |
| `speed` | Determines turn order each round (higher acts first; player wins ties). |
| `critical_chance` | Probability (%) of landing a critical hit (capped at **75%**). |

All combat math uses **Q16.16 fixed-point integers** (`rg_fx_t`) and an explicit seeded PRNG (`rg_rng_t`).

---

## 2. Turn Flow & Rotation

1. **Turn Start:** Active combatant ticks start-of-turn statuses (`shield` expiry, `burn` magic damage).
2. **Action Selection:** Combatants cycle through their equipped skill rotation (`player_skill_index`, `enemy_skill_index`).
   - **Insufficient MP Rule:** If `skill.mp_cost > actor.mp`, the combatant **skips their action** (punishing overly expensive rotations).
3. **MP-0 Fatigue & Turn Limit (Anti-Stalemate):**
   - **MP-0 Fatigue:** When a combatant's MP reaches `0`, they suffer **Fatigue**, taking **escalating damage each turn**.
   - **Turn Limit Tiebreaker:** If a battle reaches the turn limit (e.g., **30 turns**), the combatant with **higher remaining HP** wins.

---

## 3. Damage & Critical Hit Formula

1. **Raw Damage:**
   `raw = (skill.physical * attacker.physical_power / 100) + (skill.magic * attacker.magic_power / 100)`
2. **Class Affinity:** `× 1.2` if the player owns the skill's class (`RG_DAMAGE_AFFINITY_MULT`).
3. **Weak:** `× 0.75` if attacker has `weak` status.
4. **Defense Mitigation:** Mitigated by `armor` (physical) or `magic_resistance` (magic) against `battle_defense_divisor` (`100.0`).
5. **Vulnerable:** `× 1.25` if defender has `vulnerable` status.
6. **Critical Hit (Deterministic RNG):**
   - Rolled via the battle's seeded PRNG against `min(critical_chance, 75%)`.
   - On crit, final damage is multiplied by **`1.5×`** (applied **before** `shield` absorption).
7. **Shield Absorption:** `shield_value` absorbs incoming damage before `hp` is reduced.

---

## 4. Status & Skill Effects System

### Current Baseline (As-Is)
- **Burn:** Ticks at turn start (mitigated magic damage).
- **Bleed:** Triggers when attacking (mitigated physical damage, consumes 1 stack).
- **Poison:** Ticks at turn end (pure unmitigated damage).
- **Shield:** Absorbs damage; leftover shield expires at turn start.
- **Vulnerable:** `+25%` damage taken; decays 1 turn at turn end.
- **Weak:** `-25%` damage dealt; decays 1 turn at turn end.

### GDD Evolution Direction (Positional & Conditional Effects)
The status/effects system is slated for a **full overhaul** centered on **skill rotation positioning** and **conditional triggers** (e.g., *"If placed in rotation slot 2, deal +50% damage"*), making slot ordering in the shop a core tactical puzzle. *(Exact effect catalog and DSL syntax to be detailed in a dedicated spec.)*
