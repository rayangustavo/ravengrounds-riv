#include "gameplay/rg_enemy.h"

#include <stdio.h>
#include <string.h>

/* `round(base * scale)` where scale = 1 + (level - 1) / 4 (exact in Q16.16). */
static rg_fx_t rg_enemy_scale(int level) {
    return RG_FX_ONE + rg_fx_mul_int_div(RG_FX_ONE, level - 1, 4);
}

static rg_fx_t rg_enemy_rounded(rg_fx_t base, rg_fx_t scale) {
    return rg_fx_from_int(rg_fx_round(rg_fx_mul(base, scale)));
}

static rg_fx_t rg_enemy_scale_stat(rg_fx_t value, int num, int den) {
    return rg_fx_from_int(rg_fx_round(rg_fx_mul_int_div(value, num, den)));
}

static void rg_enemy_init_base(rg_enemy_t *enemy, rg_rng_t *rng, int level,
                               const rg_game_config_t *config) {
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
}

void rg_enemy_create(rg_enemy_t *enemy, rg_rng_t *rng, int level, const rg_game_config_t *config,
                     const rg_database_t *database) {
    static const int bruiser_pool[] = {5, 9, 10, 3, 15, 16, 1, 17};
    static const int caster_pool[] = {8, 13, 14, 4, 21, 6};
    static const int hexer_pool[] = {7, 11, 12, 15, 17, 21};
    static const int tank_pool[] = {2, 19, 20, 6, 23, 24};

    rg_enemy_init_base(enemy, rng, level, config);
    enemy->archetype = (rg_enemy_archetype_t)rg_rng_range(rng, 0, 3);
    enemy->is_boss = false;

    const int *pool = bruiser_pool;
    int pool_size = (int)(sizeof(bruiser_pool) / sizeof(bruiser_pool[0]));

    switch (enemy->archetype) {
    case RG_ENEMY_ARCH_BRUISER:
        snprintf(enemy->title, sizeof(enemy->title), "Bruiser");
        enemy->stats.total_physical_power =
            rg_enemy_scale_stat(enemy->stats.total_physical_power, 23, 20);
        enemy->stats.physical_power = enemy->stats.total_physical_power;
        enemy->stats.total_magic_power = rg_enemy_scale_stat(enemy->stats.total_magic_power, 9, 10);
        enemy->stats.magic_power = enemy->stats.total_magic_power;
        pool = bruiser_pool;
        pool_size = (int)(sizeof(bruiser_pool) / sizeof(bruiser_pool[0]));
        break;
    case RG_ENEMY_ARCH_CASTER:
        snprintf(enemy->title, sizeof(enemy->title), "Caster");
        enemy->stats.total_magic_power =
            rg_enemy_scale_stat(enemy->stats.total_magic_power, 23, 20);
        enemy->stats.magic_power = enemy->stats.total_magic_power;
        enemy->stats.total_mp = rg_enemy_scale_stat(enemy->stats.total_mp, 23, 20);
        enemy->stats.mp = enemy->stats.total_mp;
        enemy->stats.total_armor = rg_enemy_scale_stat(enemy->stats.total_armor, 9, 10);
        enemy->stats.armor = enemy->stats.total_armor;
        pool = caster_pool;
        pool_size = (int)(sizeof(caster_pool) / sizeof(caster_pool[0]));
        break;
    case RG_ENEMY_ARCH_HEXER:
        snprintf(enemy->title, sizeof(enemy->title), "Hexer");
        enemy->stats.total_magic_power =
            rg_enemy_scale_stat(enemy->stats.total_magic_power, 11, 10);
        enemy->stats.magic_power = enemy->stats.total_magic_power;
        enemy->stats.speed += RG_FX_ONE;
        enemy->stats.total_speed = enemy->stats.speed;
        pool = hexer_pool;
        pool_size = (int)(sizeof(hexer_pool) / sizeof(hexer_pool[0]));
        break;
    case RG_ENEMY_ARCH_TANK:
    default:
        snprintf(enemy->title, sizeof(enemy->title), "Tank");
        enemy->stats.total_hp = rg_enemy_scale_stat(enemy->stats.total_hp, 23, 20);
        enemy->stats.hp = enemy->stats.total_hp;
        enemy->stats.total_armor = rg_enemy_scale_stat(enemy->stats.total_armor, 6, 5);
        enemy->stats.armor = enemy->stats.total_armor;
        enemy->stats.total_magic_resistance =
            rg_enemy_scale_stat(enemy->stats.total_magic_resistance, 6, 5);
        enemy->stats.magic_resistance = enemy->stats.total_magic_resistance;
        if (enemy->stats.speed >= RG_FX_ONE) {
            enemy->stats.speed -= RG_FX_ONE;
        } else {
            enemy->stats.speed = 0;
        }
        enemy->stats.total_speed = enemy->stats.speed;
        pool = tank_pool;
        pool_size = (int)(sizeof(tank_pool) / sizeof(tank_pool[0]));
        break;
    }

    int active_slots =
        RG_ENEMY_BUILD_SLOTS < 2 + (level - 1) ? RG_ENEMY_BUILD_SLOTS : 2 + (level - 1);
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        if (i < active_slots && database != NULL) {
            int skill_id = pool[rg_rng_range(rng, 0, pool_size - 1)];
            enemy->build[i] = rg_database_get_skill(database, skill_id);
        } else {
            enemy->build[i] = NULL;
        }
    }
}

void rg_enemy_create_boss(rg_enemy_t *enemy, rg_rng_t *rng, int level,
                          const rg_game_config_t *config, const rg_database_t *database) {
    static const int boss_rotation[RG_ENEMY_BUILD_SLOTS] = {43, 32, 34, 36, 48};

    rg_enemy_init_base(enemy, rng, level, config);
    enemy->archetype = RG_ENEMY_ARCH_BOSS;
    enemy->is_boss = true;
    snprintf(enemy->title, sizeof(enemy->title), "Abyssal Warden");

    enemy->stats.total_hp = rg_enemy_scale_stat(enemy->stats.total_hp, 27, 20);
    enemy->stats.hp = enemy->stats.total_hp;
    enemy->stats.total_physical_power =
        rg_enemy_scale_stat(enemy->stats.total_physical_power, 6, 5);
    enemy->stats.physical_power = enemy->stats.total_physical_power;
    enemy->stats.total_magic_power = rg_enemy_scale_stat(enemy->stats.total_magic_power, 6, 5);
    enemy->stats.magic_power = enemy->stats.total_magic_power;
    enemy->stats.total_armor = rg_enemy_scale_stat(enemy->stats.total_armor, 23, 20);
    enemy->stats.armor = enemy->stats.total_armor;
    enemy->stats.total_magic_resistance =
        rg_enemy_scale_stat(enemy->stats.total_magic_resistance, 23, 20);
    enemy->stats.magic_resistance = enemy->stats.total_magic_resistance;
    enemy->stats.speed += rg_fx_from_int(2);
    enemy->stats.total_speed = enemy->stats.speed;

    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy->build[i] =
            database != NULL ? rg_database_get_skill(database, boss_rotation[i]) : NULL;
    }
}

const rg_skill_def_t *rg_enemy_get_skill(const rg_enemy_t *enemy, int slot_index) {
    if (slot_index < 0 || slot_index >= RG_ENEMY_BUILD_SLOTS) {
        return NULL;
    }
    return enemy->build[slot_index];
}

int rg_enemy_unlocked_build_slots(const rg_enemy_t *enemy) {
    if (enemy != NULL && enemy->is_boss) {
        return RG_ENEMY_BUILD_SLOTS;
    }
    int slots = 2 + (enemy->level - 1);
    return slots < RG_ENEMY_BUILD_SLOTS ? slots : RG_ENEMY_BUILD_SLOTS;
}

bool rg_enemy_is_slot_unlocked(const rg_enemy_t *enemy, int slot_index) {
    return slot_index >= 0 && slot_index < rg_enemy_unlocked_build_slots(enemy);
}
