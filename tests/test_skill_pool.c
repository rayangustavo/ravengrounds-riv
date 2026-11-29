#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_skill_pool.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Replays the Godot-generated skill-pool transcript: for each scenario the
 * pool is rebuilt from the database, seeded, then each draw/return is compared
 * against Godot's result and remaining total. */
static void test_skill_pool_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    /* The legacy Godot fixture was recorded with the 8 original base skills. */
    db.base_skill_count = 8;

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/skill_pool.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_skill_pool_t pool = {0};
    rg_rng_t rng;
    bool active = false;
    int current_scenario = -1;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 9);
        if (count < 9) {
            break;
        }

        int scenario = atoi(cells[0]);
        int seed = atoi(cells[1]);
        const char *op = cells[3];
        int a = atoi(cells[4]);
        int b = atoi(cells[5]);
        int expected_id = atoi(cells[6]);
        int expected_tier = atoi(cells[7]);
        int expected_total = atoi(cells[8]);

        if (!active || scenario != current_scenario) {
            rg_skill_pool_create_default(&pool, &db);
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_scenario = scenario;
        }

        if (strcmp(op, "init") == 0) {
            int available_ids[RG_MAX_SKILLS];
            int available_count = rg_skill_pool_available_ids(&pool, available_ids, RG_MAX_SKILLS);
            RG_CHECK_EQ_INT(available_count, a);
            for (int i = 1; i < available_count; i++) {
                RG_CHECK(available_ids[i - 1] < available_ids[i]);
            }
            RG_CHECK_EQ_INT(expected_id, -1);
        } else if (strcmp(op, "draw") == 0) {
            int drawn = rg_skill_pool_draw_random(&pool, &rng);
            RG_CHECK_EQ_INT(drawn, expected_id);
        } else if (strcmp(op, "draw_tier") == 0) {
            int drawn = rg_skill_pool_draw_random_with_tier(&pool, &rng, &db, a, b);
            RG_CHECK_EQ_INT(drawn, expected_id);
        } else if (strcmp(op, "return") == 0) {
            rg_skill_pool_return_skill(&pool, a);
        } else {
            RG_CHECK(false);
        }

        if (strcmp(op, "draw") == 0 || strcmp(op, "draw_tier") == 0) {
            const rg_skill_def_t *definition = rg_database_get_skill(&db, expected_id);
            RG_CHECK_EQ_INT(definition != NULL ? definition->tier : -1, expected_tier);
        }

        RG_CHECK_EQ_INT(rg_skill_pool_total_available(&pool), expected_total);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* Mirrors the original `test_pool_lifecycle`: drawing removes a copy and
 * returning it restores the total. */
static void test_skill_pool_lifecycle(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_skill_pool_t pool;
    rg_skill_pool_create_default(&pool, &db);

    int initial_total = rg_skill_pool_total_available(&pool);
    RG_CHECK(initial_total > 0);

    rg_rng_t rng;
    rg_rng_seed(&rng, 999);
    int drawn_id = rg_skill_pool_draw_random(&pool, &rng);
    RG_CHECK(drawn_id > 0);
    RG_CHECK_EQ_INT(rg_skill_pool_total_available(&pool), initial_total - 1);

    rg_skill_pool_return_skill(&pool, drawn_id);
    RG_CHECK_EQ_INT(rg_skill_pool_total_available(&pool), initial_total);
}

/* Mirrors the original `test_tier_filtering`: `max_tier` limits what can be
 * drawn, but `always_allow_id` (the starter skill) bypasses the limit. */
static void test_skill_pool_tier_filtering(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_skill_pool_t pool;
    rg_skill_pool_create_default(&pool, &db);
    rg_rng_t rng;
    rg_rng_seed(&rng, 42);
    for (int i = 0; i < 10; i++) {
        int drawn_id = rg_skill_pool_draw_random_with_tier(&pool, &rng, &db, 1, -1);
        if (drawn_id != -1) {
            const rg_skill_def_t *definition = rg_database_get_skill(&db, drawn_id);
            RG_CHECK(definition != NULL);
            RG_CHECK_EQ_INT(definition != NULL ? definition->tier : -1, 1);
        }
    }

    rg_skill_pool_t pool2;
    rg_skill_pool_create_default(&pool2, &db);
    rg_rng_seed(&rng, 100);
    bool found_starter = false;
    for (int i = 0; i < 30; i++) {
        int drawn_id = rg_skill_pool_draw_random_with_tier(&pool2, &rng, &db, 1, 8);
        if (drawn_id == 8) {
            found_starter = true;
            break;
        }
    }
    RG_CHECK(found_starter);
}

/* Draining every copy yields -1 rather than looping. */
static void test_skill_pool_drains_to_empty(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_skill_pool_t pool;
    rg_skill_pool_create_default(&pool, &db);

    rg_rng_t rng;
    rg_rng_seed(&rng, 7);
    int draws = 0;
    while (rg_skill_pool_draw_random(&pool, &rng) != -1) {
        draws++;
        RG_CHECK(draws <= 1000);
        if (draws > 1000) {
            break;
        }
    }
    RG_CHECK_EQ_INT(rg_skill_pool_total_available(&pool), 0);
    RG_CHECK_EQ_INT(rg_skill_pool_draw_random(&pool, &rng), -1);
}

int main(void) {
    RG_RUN(test_skill_pool_matches_godot);
    RG_RUN(test_skill_pool_lifecycle);
    RG_RUN(test_skill_pool_tier_filtering);
    RG_RUN(test_skill_pool_drains_to_empty);
    return rg_test_report();
}
