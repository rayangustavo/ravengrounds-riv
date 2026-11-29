# 01 — Core Loop & Run Structure

## 1. Run Format

RAVENGROUNDS uses a **Super Auto Pets–inspired** finite run structure:
- **Victory Target:** **10 wins** (`target_wins = 10`).
- **Lives:** **3 lives** (`start_lives = 3`).
- **Maximum Run Length:** **12 rounds** (10 wins + up to 2 losses; a 3rd loss ends the run in Defeat).
- **Determinism:** Every run is seeded via `riv->incard` (or derived deterministically by `src/riv` when no incard is provided). Given `(seed, inputs)`, the entire sequence of shop offers, drafts, armor rolls, and battle outcomes is reproducible bit-for-bit.

---

## 2. State Machine & Turn Cadence

```
Title Menu ──► Race Select ──► [Round Loop] ──► Run Complete (Victory) / Game Over (Defeat)
                                    │
        ┌───────────────────────────▼───────────────────────────┐
        │ 1. Class Draft (only at start of Round 3 & Round 6)   │
        │ 2. Shop Phase (10 SP budget; buy, sell, merge, swap)  │
        │ 3. Auto-Battle (HP/MP restored to 100% before fight)  │
        │ 4. Resolution:                                        │
        │    • Win  → rounds_won++, current_round++,            │
        │             Player Level Up, Armor Choice (1 of 3)    │
        │    • Loss → lives--, current_round++                  │
        │             (NO Level Up, NO Armor Choice)            │
        └───────────────────────────────────────────────────────┘
```

### Phase Details
1. **Race Select (Run Start):**
   - Player chooses a starting race, enters Round 1 as a **Novice** (0 classes), and receives **10 SP** (`shop_start_sp`).
2. **Class Drafts (Dual-Class Progression):**
   - **1st Class Draft:** Triggered at the start of **Round 3** (`active_class_count == 0`). Player picks 1 of 3 offered classes.
   - **2nd Class Draft:** Triggered at the start of **Round 6** (`active_class_count == 1`). Player picks 1 of 3 offered classes (excluding already-owned class).
   - **Affinity Weighting:** The eligible class whose skills were cast most frequently so far has a **50% guaranteed chance** of appearing in the 3 choices, rewarding intentional build direction.
3. **Shop Phase:**
   - Every round resets `skill_points = 10` (`shop_start_sp`). Unused SP does **not** carry over between rounds.
   - Player buys/sells skills, refreshes offers, reorders rotation slots, and merges 3 identical copies into a higher-level skill.
4. **Auto-Battle & Resolution:**
   - Both player and enemy start every battle with full HP and MP.
   - **On Victory:** `rounds_won++`, `current_round++`, player levels up (`rg_player_level_up`), shop refreshes to 10 SP, and player chooses **1 of 3 generated Armor pieces** before entering the next shop.
   - **On Defeat:** `lives--`, `current_round++`, shop refreshes to 10 SP. **High-stakes rule:** losing grants **no Level Up** and **no Armor reward**, creating real pressure to recover through smarter skill/shop decisions.
5. **10th-Win Boss Climax:**
   - The encounter for the **10th win** (`rounds_won == 9`) is a **Boss Climax** fight with distinct encounter identity/stakes rather than a standard linear mob.
