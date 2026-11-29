#ifndef RG_BATTLE_H
#define RG_BATTLE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/rg_config.h"
#include "gameplay/rg_enemy.h"
#include "gameplay/rg_player.h"
#include "gameplay/rg_rng.h"
#include "gameplay/rg_status.h"
#include "gameplay/rg_traits.h"

/*
 * Deterministic, headless simulation of a turn-based battle. Mirrors the
 * original `BattleSimulation` (and its `TurnResult`), driving the player and
 * enemy in speed order and resolving skills, statuses and damage.
 *
 * The simulation mutates the passed player and enemy stat blocks (HP/MP are
 * spent) and owns only its own turn bookkeeping and per-combatant status.
 */

typedef enum {
    RG_BATTLE_IN_PROGRESS = 0,
    RG_BATTLE_PLAYER_WON = 1,
    RG_BATTLE_ENEMY_WON = 2
} rg_battle_outcome_t;

/* A turn can produce at most 8 events (burn + bleed + attack + turn-end poison
 * per combatant); the buffer leaves headroom. */
#define RG_BATTLE_MAX_DAMAGE_EVENTS 16
#define RG_BATTLE_MAX_SKILL_CASTS 8
#define RG_BATTLE_TARGET_MAX 8
#define RG_BATTLE_TYPE_MAX 16
#define RG_BATTLE_MAX_TURNS 30

typedef struct {
    char target[RG_BATTLE_TARGET_MAX]; /* "player" or "enemy" */
    char type[RG_BATTLE_TYPE_MAX];     /* physical, magic, burn, bleed, poison, fatigue */
    rg_fx_t amount;
    rg_fx_t absorbed;
    rg_fx_t hp_damage;
    bool is_crit;
} rg_damage_event_t;

typedef struct {
    int turn_number;
    rg_battle_outcome_t outcome;
    int actions_taken;
    rg_fx_t player_damage;
    rg_fx_t enemy_damage;
    rg_damage_event_t damage_events[RG_BATTLE_MAX_DAMAGE_EVENTS];
    int damage_event_count;
    int skill_casts[RG_BATTLE_MAX_SKILL_CASTS]; /* class ids cast by the player */
    int skill_cast_count;
} rg_turn_result_t;

typedef struct {
    rg_player_t *player;
    rg_enemy_t *enemy;
    rg_game_config_t config;
    int turn_number;
    int player_skill_index;
    int enemy_skill_index;
    int player_active_slot_index;
    int enemy_active_slot_index;
    rg_battle_outcome_t outcome;
    rg_status_t player_status;
    rg_status_t enemy_status;
    rg_rng_t rng;
    int player_fatigue_turns;
    int enemy_fatigue_turns;
    rg_trait_bonuses_t player_traits;
    rg_fx_t player_extra_mp;
} rg_battle_t;

void rg_battle_init(rg_battle_t *battle, rg_player_t *player, rg_enemy_t *enemy,
                    const rg_game_config_t *config);

void rg_battle_seed(rg_battle_t *battle, uint64_t seed);

bool rg_battle_is_over(const rg_battle_t *battle);

int rg_battle_player_rotation_size(const rg_battle_t *battle);
int rg_battle_enemy_rotation_size(const rg_battle_t *battle);
int rg_battle_player_next_slot_index(const rg_battle_t *battle);
int rg_battle_enemy_next_slot_index(const rg_battle_t *battle);
const rg_skill_def_t *rg_battle_player_next_skill(const rg_battle_t *battle);
const rg_skill_def_t *rg_battle_enemy_next_skill(const rg_battle_t *battle);

/* Resolves one turn into `result`. Does nothing but report the outcome when the
 * battle is already over. */
void rg_battle_execute_turn(rg_battle_t *battle, rg_turn_result_t *result);

/* Runs up to `max_turns` turns, writing each turn into `result`. Returns false
 * when no turn ran (result untouched), mirroring the original returning null. */
bool rg_battle_run_to_completion(rg_battle_t *battle, int max_turns, rg_turn_result_t *result);

#endif /* RG_BATTLE_H */
