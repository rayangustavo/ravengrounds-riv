# Golden regression fixtures

Machine-readable CSV fixtures replayed by the native test suite to guard
against unintended regressions in RNG streams, combat, shop, and run logic.

## Files

| File | Contents |
| ---- | -------- |
| `rng_stream.csv` | `rg_rng_next` / `rg_rng_range` streams per seed. |
| `randf.csv` | `rg_rng_coin` outputs paired with the next `rg_rng_next` per seed (value and draw count). |
| `armor_rolls.csv` | `rg_armor_gen` outputs per seed/level/slot. |
| `armor_choices.csv` | `rg_armor_gen_roll_choices` groups per seed/level/count. |
| `player_create.csv` | `rg_player` creation, Novice creation and class application. |
| `enemy_create.csv` | `rg_enemy` sprites, scaled stats and builds. |
| `battle_transcript.csv` | Turn-by-turn `rg_battle` results (outcome, damage, HP/MP, status stacks, damage events). |
| `skill_pool.csv` | `rg_skill_pool` draw/return/tier-filter transcripts per seed. |
| `skill_shop.csv` | `rg_skill_shop` buy/sell/refresh/merge/swap transcripts per seed. |
| `game_run.csv` | `rg_game_run` lifecycle transcripts (win/lose transitions, class drafts, armour rewards) per seed. |

Fixture rows are CSV, may start with `#` comments, and are read by tests with
`tests/rg_fixture.h` (streaming, no row cap, unlike `rg_csv`).
