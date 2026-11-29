#ifndef RG_ENEMY_H
#define RG_ENEMY_H

#include <stdbool.h>

#include "core/rg_config.h"
#include "core/rg_database.h"
#include "gameplay/rg_rng.h"
#include "gameplay/rg_stats.h"

/*
 * The opponent combatant in a battle. Mirrors the original `Enemy`.
 *
 * Stats scale with level and the skill build is filled from the database with
 * its seeded PRNG, so encounters are reproducible. Build slots are pointers
 * into the database; NULL is an empty slot.
 */

#define RG_ENEMY_BUILD_SLOTS 5
#define RG_ENEMY_TITLE_MAX 32

typedef enum {
    RG_ENEMY_ARCH_BRUISER = 0,
    RG_ENEMY_ARCH_CASTER = 1,
    RG_ENEMY_ARCH_HEXER = 2,
    RG_ENEMY_ARCH_TANK = 3,
    RG_ENEMY_ARCH_BOSS = 4
} rg_enemy_archetype_t;

typedef struct {
    int level;
    int sprite;
    int art_x;
    int art_y;
    rg_enemy_archetype_t archetype;
    bool is_boss;
    char title[RG_ENEMY_TITLE_MAX];
    rg_stats_t stats;
    const rg_skill_def_t *build[RG_ENEMY_BUILD_SLOTS];
} rg_enemy_t;

void rg_enemy_create(rg_enemy_t *enemy, rg_rng_t *rng, int level, const rg_game_config_t *config,
                     const rg_database_t *database);

void rg_enemy_create_boss(rg_enemy_t *enemy, rg_rng_t *rng, int level,
                          const rg_game_config_t *config, const rg_database_t *database);

/* The build skill at `slot_index`, or NULL when empty/out of range. */
const rg_skill_def_t *rg_enemy_get_skill(const rg_enemy_t *enemy, int slot_index);

int rg_enemy_unlocked_build_slots(const rg_enemy_t *enemy);
bool rg_enemy_is_slot_unlocked(const rg_enemy_t *enemy, int slot_index);

#endif /* RG_ENEMY_H */
