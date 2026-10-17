#include "gameplay/rg_enemy.h"

#include <string.h>

/* `round(base * scale)` where scale = 1 + (level - 1) / 4 (exact in Q16.16). */
static rg_fx_t rg_enemy_scale(int level) {
    return RG_FX_ONE + rg_fx_mul_int_div(RG_FX_ONE, level - 1, 4);
}

static rg_fx_t rg_enemy_rounded(rg_fx_t base, rg_fx_t scale) {
    return rg_fx_from_int(rg_fx_round(rg_fx_mul(base, scale)));
}

void rg_enemy_create(rg_enemy_t *enemy, rg_rng_t *rng, int level, const rg_game_config_t *config,
                     const rg_database_t *database) {
    memset(enemy, 0, sizeof(*enemy));
    enemy->level = level;
    enemy->art_x = 32;
    enemy->art_y = 128;
    enemy->sprite = rg_rng_range(rng, 0, 2);

    if (config == NULL) {
        enemy->stats = rg_stats_make();
    } else {
        rg_fx_t scale = rg_enemy_scale(level);
        enemy->stats.total_hp = rg_enemy_rounded(rg_fx_from_double(config->enemy_base_hp), scale);
        enemy->stats.hp = enemy->stats.total_hp;
        enemy->stats.total_mp = rg_enemy_rounded(rg_fx_from_double(config->enemy_base_mp), scale);
        enemy->stats.mp = enemy->stats.total_mp;
        enemy->stats.total_physical_power =
            rg_enemy_rounded(rg_fx_from_double(config->enemy_base_physical_power), scale);
        enemy->stats.physical_power = enemy->stats.total_physical_power;
        enemy->stats.total_magic_power =
            rg_enemy_rounded(rg_fx_from_double(config->enemy_base_magic_power), scale);
        enemy->stats.magic_power = enemy->stats.total_magic_power;
        enemy->stats.total_armor =
            rg_enemy_rounded(rg_fx_from_double(config->enemy_base_armor), scale);
        enemy->stats.armor = enemy->stats.total_armor;
        enemy->stats.total_magic_resistance =
            rg_enemy_rounded(rg_fx_from_double(config->enemy_base_magic_resistance), scale);
        enemy->stats.magic_resistance = enemy->stats.total_magic_resistance;
    }
    enemy->stats.speed = rg_fx_from_int(level - 1);
    enemy->stats.total_speed = enemy->stats.speed;

    int active_slots =
        RG_ENEMY_BUILD_SLOTS < 2 + (level - 1) ? RG_ENEMY_BUILD_SLOTS : 2 + (level - 1);
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        if (i < active_slots && database != NULL) {
            int skill_id = rg_rng_range(rng, 1, 8);
            enemy->build[i] = rg_database_get_skill(database, skill_id);
        } else {
            enemy->build[i] = NULL;
        }
    }
}

const rg_skill_def_t *rg_enemy_get_skill(const rg_enemy_t *enemy, int slot_index) {
    if (slot_index < 0 || slot_index >= RG_ENEMY_BUILD_SLOTS) {
        return NULL;
    }
    return enemy->build[slot_index];
}

int rg_enemy_unlocked_build_slots(const rg_enemy_t *enemy) {
    int slots = 2 + (enemy->level - 1);
    return slots < RG_ENEMY_BUILD_SLOTS ? slots : RG_ENEMY_BUILD_SLOTS;
}

bool rg_enemy_is_slot_unlocked(const rg_enemy_t *enemy, int slot_index) {
    return slot_index >= 0 && slot_index < rg_enemy_unlocked_build_slots(enemy);
}
