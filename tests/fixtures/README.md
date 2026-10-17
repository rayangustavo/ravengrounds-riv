# Golden parity fixtures

Machine-readable fixtures generated from the **Godot original**
(`<reference-godot-project>`), which is the source of truth for game rules.
Native tests replay them against the C port to prove 1:1 behaviour.

## Regenerating

```sh
tests/fixtures/generate.sh [section ...]     # default: all sections
```

Requirements:

- the Godot 4.3 binary (`GODOT=...` to override the default path);
- the project (`PROJECT=...` to override), **never modified** by this script.

Godot runs as a Windows binary through WSL interop, so paths must be translated
with `wslpath -w`. A plain `<windows-drive>/...` argument is *not* understood by the
Windows process — hence the wrapper (the command quoted in older notes fails
with "Invalid project path").

The generator (`gen_fixtures.gd`) lives in this repository and is loaded from
outside the Godot project via an absolute UNC path; it prints rows between
`---RG-FIXTURE-BEGIN---/---RG-FIXTURE-END---` markers so the wrapper can discard
Godot's banner.

## Files

| File | Section | Contents |
| ---- | ------- | -------- |
| `rng_stream.csv` | `rng` | `randi()` / `randi_range()` streams per seed — anchors the PCG parity of `rg_rng`. |
| `randf.csv` | `randf` | `randf() < 0.5` coins paired with the next `randi()` per seed — anchors `rg_rng_coin` (value and draw count). |
| `armor_rolls.csv` | `armor` | `ArmorGenerator.roll` outputs per seed/level/slot — anchors `rg_armor_gen`. |
| `armor_choices.csv` | `armor_choices` | `ArmorGenerator.roll_choices` groups per seed/level/count — anchors `rg_armor_gen_roll_choices`. |
| `player_create.csv` | `player` | `PlayerCharacter` creation, Novice creation and class application — anchors `rg_player`. |
| `enemy_create.csv` | `enemy` | `Enemy.create` sprites, scaled stats and builds — anchors `rg_enemy`. |
| `battle_transcript.csv` | `battle` | Turn-by-turn `BattleSimulation` results (outcome, damage, HP/MP, status stacks, damage events) — anchors `rg_battle`. |
| `skill_pool.csv` | `skill_pool` | `SkillPool` draw/return/tier-filter transcripts per seed — anchors `rg_skill_pool`. |
| `skill_shop.csv` | `skill_shop` | `SkillShop` buy/sell/refresh/merge/swap transcripts per seed — anchors `rg_skill_shop`. |
| `game_run.csv` | `game_run` | `GameRun` lifecycle transcripts (win/lose transitions, class drafts, armour rewards) per seed — anchors `rg_game_run`. |

Fixture rows are CSV, may start with `#` comments, and are read by tests with
`tests/rg_fixture.h` (streaming, no row cap, unlike `rg_csv`).
