# 04 — Skills, Shop & Economy

## 1. Skill Economy (`rg_skill_shop`, `game_config.csv`)

- **Round Budget:** `10 SP` (`shop_start_sp = 10`) every round (including Round 1 Novice). Unused SP does **not** carry over.
- **Buy Cost:** `3 SP` (`shop_buy_cost = 3`).
- **Refresh Cost:** `1 SP` (`shop_refresh_cost = 1`).
- **Sell Gain:** `1 SP` for base (level-1) skills; **`2 SP` for upgraded/merged skills** (`level >= 2`).

---

## 2. Shop Progression & Mechanics

- **Offer Slots by Player Level:**
  - Level 1–2: **3** offer slots
  - Level 3–4: **4** offer slots
  - Level 5+: **5** offer slots
- **Skill Tiers by Player Level:**
  - Level 1: Tier 1 unlocked
  - Level 2: Tier 2 unlocked
  - Level 3+: Tier 3 unlocked
- **3-into-1 Merging:** Owning/buying **3 identical level-1 copies** automatically merges them into a **level-2** upgraded skill.
- **Freeze / Lock (GDD Addition):** Players can **freeze/lock** individual shop offer slots so they persist across round transitions instead of returning to `rg_skill_pool`.
- **Rotation Reordering:** Players can freely swap skills between their build slots in the shop, which directly interacts with positional/conditional skill effects.

---

## 3. Skill Catalog (`skills.csv`)

- **Current Baseline:** 16 skills across 8 classes (~2 per class).
- **GDD Target:** Expand `skills.csv` to at least **3–4 skills per class (24–32+ total)** in the near term (with a long-term target of **5–6 skills per class**) to properly support Class Traits and positional rotation synergies.

---

## 4. Armor & Equipment (`rg_armor.h`, `rg_armor_gen.c`)

- **6 Equipment Slots:** `HELMET`, `CHEST`, `LEGS`, `BOOTS`, `WEAPON1`, `WEAPON2`.
- **Acquisition:** After each **victory**, the player chooses **1 of 3** procedurally generated equipment pieces. Replaced items move to the player's bag.
- **Role:** Pure stat-boosting gear (HP, MP, Physical/Magic Power, Armor, Magic Resistance, Speed, Critical Chance) with **clear tier/rarity signaling** in the reward modal and UI.
