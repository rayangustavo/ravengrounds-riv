#ifndef RG_GAME_RUN_H
#define RG_GAME_RUN_H

#include <stdbool.h>
#include <stdint.h>

#include "core/rg_database.h"
#include "gameplay/rg_armor.h"
#include "gameplay/rg_battle.h"
#include "gameplay/rg_enemy.h"
#include "gameplay/rg_player.h"
#include "gameplay/rg_rng.h"
#include "gameplay/rg_skill_pool.h"
#include "gameplay/rg_skill_shop.h"

/*
 * The full mutable state of one run. Mirrors the original `GameRun`: Super
 * Auto Pets format, 10 wins to conquer, 3 lives.
 *
 * Owns its player, enemy, skill pool and shop by value; the shop's pointers are
 * wired to them once at start, so a run must be started in place and never
 * copied afterwards. Its PRNG is seeded explicitly by the caller (the RIV layer
 * derives the seed from game parameters); there is no wall-clock/randomize path.
 */

#define RG_GAME_RUN_ARMOR_CHOICES 3
#define RG_GAME_RUN_TARGET_WINS 10
#define RG_GAME_RUN_START_LIVES 3

typedef struct {
    const rg_database_t *database;
    const rg_game_config_t *config;
    rg_rng_t rng;
    rg_player_t player;
    rg_enemy_t enemy;
    rg_skill_pool_t pool;
    rg_skill_shop_t shop;
    int rounds_won;
    int current_round;
    int lives;
    int max_lives;
    int target_wins;
    int class_casts[RG_MAX_CLASSES]; /* class id -> cast count */
    rg_armor_t armor_choices[RG_GAME_RUN_ARMOR_CHOICES];
    int armor_choice_count;
    int selected_armor_index;
} rg_game_run_t;

/* Starts a run: creates the player (a class when `class_id` is valid, otherwise
 * a Novice with standard starting SP (`shop_start_sp`)), the pool, the shop with
 * populated offers, and a level-1 enemy. The PRNG is seeded with `seed`. */
void rg_game_run_start(rg_game_run_t *run, const rg_database_t *database, int class_id,
                       uint64_t seed, const char *race_id);

void rg_game_run_start_novice(rg_game_run_t *run, const rg_database_t *database, uint64_t seed,
                              const char *race_id);

void rg_game_run_record_skill_cast(rg_game_run_t *run, int class_id);
int rg_game_run_class_cast_count(const rg_game_run_t *run, int class_id);

/* Restores HP/MP and initialises `battle` over the current player and enemy. */
void rg_game_run_prepare_battle(rg_game_run_t *run, rg_battle_t *battle);

void rg_game_run_on_battle_won(rg_game_run_t *run);
void rg_game_run_on_battle_lost(rg_game_run_t *run);

bool rg_game_run_is_over(const rg_game_run_t *run);
bool rg_game_run_is_completed(const rg_game_run_t *run);

/* True when the player should draft a class before the shop (after round 2 with
 * no class, or after round 5 with one). */
bool rg_game_run_should_draft_class(const rg_game_run_t *run);

/* Rolls up to 3 draft class ids into `out_class_ids` (at most `max_ids`),
 * returning how many were written. */
int rg_game_run_roll_class_draft_choices(rg_game_run_t *run, int *out_class_ids, int max_ids);

void rg_game_run_select_drafted_class(rg_game_run_t *run, int class_id);

/* Rolls 3 armour reward choices, storing them in the run. Returns the count. */
int rg_game_run_generate_armor_reward(rg_game_run_t *run);

/* Equips choice `index`, bagging whatever it replaced. Returns the equipped
 * piece, or an empty slot when `index` is out of range. Clears the rewards. */
rg_armor_opt_t rg_game_run_confirm_armor_reward(rg_game_run_t *run, int index);

#endif /* RG_GAME_RUN_H */
