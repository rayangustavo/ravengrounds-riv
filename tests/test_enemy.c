#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_enemy.h"
#include "tests/rg_db.h"
#include "tests/rg_test.h"

static void test_enemy_archetypes_and_boss(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    bool seen[4] = {false, false, false, false};
    for (int seed = 1; seed <= 40; seed++) {
        rg_rng_t rng;
        rg_rng_seed(&rng, (uint64_t)seed);
        rg_enemy_t enemy;
        rg_enemy_create(&enemy, &rng, 1, &db.config, &db);
        RG_CHECK(!enemy.is_boss);
        RG_CHECK(enemy.archetype >= RG_ENEMY_ARCH_BRUISER && enemy.archetype <= RG_ENEMY_ARCH_TANK);
        seen[(int)enemy.archetype] = true;
        if (enemy.archetype == RG_ENEMY_ARCH_BRUISER) {
            RG_CHECK_STR_EQ(enemy.title, "Bruiser");
            RG_CHECK_EQ_INT(rg_fx_round(enemy.stats.total_physical_power), 12);
        } else if (enemy.archetype == RG_ENEMY_ARCH_CASTER) {
            RG_CHECK_STR_EQ(enemy.title, "Caster");
            RG_CHECK_EQ_INT(rg_fx_round(enemy.stats.total_mp), 115);
        } else if (enemy.archetype == RG_ENEMY_ARCH_HEXER) {
            RG_CHECK_STR_EQ(enemy.title, "Hexer");
            RG_CHECK_EQ_INT(rg_fx_round(enemy.stats.speed), 1);
        } else if (enemy.archetype == RG_ENEMY_ARCH_TANK) {
            RG_CHECK_STR_EQ(enemy.title, "Tank");
            RG_CHECK_EQ_INT(rg_fx_round(enemy.stats.total_hp), 115);
        }
    }
    RG_CHECK(seen[0] && seen[1] && seen[2] && seen[3]);

    /* 10th-win Boss Climax: Abyssal Warden. */
    rg_rng_t boss_rng;
    rg_rng_seed(&boss_rng, 77);
    rg_enemy_t boss;
    rg_enemy_create_boss(&boss, &boss_rng, 1, &db.config, &db);
    RG_CHECK(boss.is_boss);
    RG_CHECK_EQ_INT(boss.archetype, RG_ENEMY_ARCH_BOSS);
    RG_CHECK_STR_EQ(boss.title, "Abyssal Warden");
    RG_CHECK_EQ_INT(rg_fx_round(boss.stats.total_hp), 135);
    RG_CHECK_EQ_INT(rg_fx_round(boss.stats.total_physical_power), 12);
    RG_CHECK_EQ_INT(rg_fx_round(boss.stats.total_magic_power), 12);
    RG_CHECK_EQ_INT(rg_fx_round(boss.stats.total_armor), 6);
    RG_CHECK_EQ_INT(rg_fx_round(boss.stats.speed), 2);
    RG_CHECK_EQ_INT(rg_enemy_unlocked_build_slots(&boss), 5);
    RG_CHECK_EQ_INT(boss.build[0]->id, 43);
    RG_CHECK_EQ_INT(boss.build[1]->id, 32);
    RG_CHECK_EQ_INT(boss.build[2]->id, 34);
    RG_CHECK_EQ_INT(boss.build[3]->id, 36);
    RG_CHECK_EQ_INT(boss.build[4]->id, 48);
}

static void test_enemy_scaling(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 20);

    rg_enemy_t level1;
    rg_enemy_create(&level1, &rng, 1, &db.config, &db);
    RG_CHECK_EQ_INT(level1.level, 1);
    RG_CHECK_EQ_INT(rg_enemy_unlocked_build_slots(&level1), 2);

    int count1 = 0;
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        if (rg_enemy_get_skill(&level1, i) != NULL) {
            count1++;
        }
    }
    RG_CHECK_EQ_INT(count1, 2);

    rg_enemy_t level4;
    rg_enemy_create(&level4, &rng, 4, &db.config, &db);
    RG_CHECK_EQ_INT(level4.level, 4);
    RG_CHECK(level4.stats.total_hp >= rg_fx_from_int(175));
    RG_CHECK_EQ_INT(rg_enemy_unlocked_build_slots(&level4), 5);
}

int main(void) {
    RG_RUN(test_enemy_archetypes_and_boss);
    RG_RUN(test_enemy_scaling);
    return rg_test_report();
}
