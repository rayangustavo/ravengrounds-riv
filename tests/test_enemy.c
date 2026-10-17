#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_enemy.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Replays the Godot-generated enemies: same seed and level must yield the same
 * sprite, scaled stats and rolled skill build. */
static void test_enemy_create_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/enemy_create.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_rng_t rng;
    bool active = false;
    int current_seed = -1;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 15);
        if (count < 15) {
            break;
        }

        int seed = atoi(cells[0]);
        int level = atoi(cells[1]);
        if (!active || seed != current_seed) {
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_seed = seed;
        }

        rg_enemy_t enemy;
        rg_enemy_create(&enemy, &rng, level, &db.config, &db);

        RG_CHECK_EQ_INT(enemy.level, level);
        RG_CHECK_EQ_INT(enemy.sprite, atoi(cells[2]));
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.total_hp), strtod(cells[3], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.total_mp), strtod(cells[4], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.physical_power), strtod(cells[5], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.magic_power), strtod(cells[6], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.armor), strtod(cells[7], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.magic_resistance), strtod(cells[8], NULL), 0.001);
        RG_CHECK_NEAR(rg_fx_to_double(enemy.stats.speed), strtod(cells[9], NULL), 0.001);
        for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
            const rg_skill_def_t *skill = rg_enemy_get_skill(&enemy, i);
            RG_CHECK_EQ_INT(skill != NULL ? skill->id : -1, atoi(cells[10 + i]));
        }
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* Mirrors tests/unit/test_enemy.gd scaling expectations. */
static void test_enemy_scaling(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 20);

    rg_enemy_t level1;
    rg_enemy_create(&level1, &rng, 1, &db.config, &db);
    RG_CHECK_EQ_INT(level1.level, 1);
    RG_CHECK_NEAR(rg_fx_to_double(level1.stats.speed), 0.0, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(level1.stats.total_hp), db.config.enemy_base_hp, 0.001);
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
    RG_CHECK_NEAR(rg_fx_to_double(level4.stats.speed), 3.0, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(level4.stats.total_hp), 175.0, 0.001);
    RG_CHECK_EQ_INT(rg_enemy_unlocked_build_slots(&level4), 5);
}

int main(void) {
    RG_RUN(test_enemy_create_matches_godot);
    RG_RUN(test_enemy_scaling);
    return rg_test_report();
}
