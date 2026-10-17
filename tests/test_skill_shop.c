#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_skill_shop.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Compares the full shop/player/pool state after an op against a fixture row.
 * Column layout is documented by the header of `fixtures/skill_shop.csv`. */
static void check_shop_state(const char **cells, const rg_player_t *player,
                             const rg_skill_shop_t *shop, const rg_skill_pool_t *pool) {
    RG_CHECK_EQ_INT(shop->skill_points, atoi(cells[12]));
    RG_CHECK_EQ_INT(rg_player_unlocked_build_slots(player), atoi(cells[13]));
    RG_CHECK_EQ_INT(player->level, atoi(cells[14]));
    RG_CHECK_EQ_INT(rg_skill_shop_active_offer_count(shop), atoi(cells[15]));
    RG_CHECK_EQ_INT(rg_skill_shop_max_unlocked_tier(shop), atoi(cells[16]));

    for (int i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        const rg_skill_def_t *skill = rg_player_get_skill(player, i);
        RG_CHECK_EQ_INT(skill != NULL ? skill->id : -1, atoi(cells[17 + i]));
    }
    for (int i = 0; i < RG_SHOP_OFFER_COUNT; i++) {
        const rg_skill_def_t *offer = shop->offers[i];
        RG_CHECK_EQ_INT(offer != NULL ? offer->id : -1, atoi(cells[22 + i]));
    }
    RG_CHECK_EQ_INT(rg_skill_pool_total_available(pool), atoi(cells[27]));
}

/* Replays the Godot-generated shop transcript: each scenario rebuilds the
 * player/pool/shop from a seed, then every op is applied and the resulting
 * state compared against Godot's. */
static void test_skill_shop_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/skill_shop.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_player_t player = {0};
    rg_skill_pool_t pool = {0};
    rg_skill_shop_t shop = {0};
    rg_rng_t rng;
    bool active = false;
    int current_scenario = -1;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 28);
        if (count < 28) {
            break;
        }

        int scenario = atoi(cells[0]);
        int seed = atoi(cells[1]);
        int class_id = atoi(cells[2]);
        const char *op = cells[4];
        int a = atoi(cells[5]);
        int b = atoi(cells[6]);
        int expected_result = atoi(cells[7]);

        if (!active || scenario != current_scenario) {
            rg_rng_seed(&rng, (uint64_t)seed);
            rg_player_create(&player, rg_database_get_class(&db, class_id), &db, &rng);
            rg_skill_pool_create_default(&pool, &db);
            rg_skill_shop_init(&shop, &player, &pool, &db, &db.config);
            active = true;
            current_scenario = scenario;
        }

        int result = 0;
        int slot_i = -1;
        int slot_j = -1;
        int slot_k = -1;
        int upgraded_id = -1;

        if (strcmp(op, "init") == 0) {
            /* Freshly initialised; nothing to apply. */
        } else if (strcmp(op, "populate") == 0) {
            rg_skill_shop_populate_offers(&shop, &rng);
        } else if (strcmp(op, "refresh") == 0) {
            result = rg_skill_shop_refresh(&shop, &rng) ? 1 : 0;
        } else if (strcmp(op, "buy") == 0) {
            result = rg_skill_shop_buy(&shop, a, b) ? 1 : 0;
        } else if (strcmp(op, "sell") == 0) {
            result = rg_skill_shop_sell(&shop, a) ? 1 : 0;
        } else if (strcmp(op, "can_upgrade") == 0) {
            result = rg_skill_shop_can_upgrade_with_offer(&shop, a) ? 1 : 0;
        } else if (strcmp(op, "merge") == 0) {
            rg_skill_merge_result_t merge = rg_skill_shop_check_and_execute_merge(&shop);
            result = merge.merged ? 1 : 0;
            slot_i = merge.slot_i;
            slot_j = merge.slot_j;
            slot_k = merge.slot_k;
            upgraded_id = merge.upgraded_skill != NULL ? merge.upgraded_skill->id : -1;
        } else if (strcmp(op, "buy_upgrade") == 0) {
            rg_skill_merge_result_t merge = rg_skill_shop_buy_and_upgrade(&shop, a, b);
            result = merge.merged ? 1 : 0;
            slot_i = merge.slot_i;
            slot_j = merge.slot_j;
            slot_k = merge.slot_k;
            upgraded_id = merge.upgraded_skill != NULL ? merge.upgraded_skill->id : -1;
        } else if (strcmp(op, "swap_offers") == 0) {
            rg_skill_shop_swap_offers(&shop, a, b);
        } else if (strcmp(op, "swap_builds") == 0) {
            rg_skill_shop_swap_build_slots(&shop, a, b);
        } else if (strcmp(op, "move") == 0) {
            result = rg_skill_shop_move_build_to_offer(&shop, a, b) ? 1 : 0;
        } else if (strcmp(op, "set_build") == 0) {
            rg_player_set_skill(&player, a, b >= 0 ? rg_database_get_skill(&db, b) : NULL);
        } else if (strcmp(op, "set_offer") == 0) {
            shop.offers[a] = b >= 0 ? rg_database_get_skill(&db, b) : NULL;
        } else if (strcmp(op, "set_level") == 0) {
            player.level = a;
        } else if (strcmp(op, "set_sp") == 0) {
            shop.skill_points = a;
        } else {
            RG_CHECK(false);
        }

        RG_CHECK_EQ_INT(result, expected_result);
        RG_CHECK_EQ_INT(slot_i, atoi(cells[8]));
        RG_CHECK_EQ_INT(slot_j, atoi(cells[9]));
        RG_CHECK_EQ_INT(slot_k, atoi(cells[10]));
        RG_CHECK_EQ_INT(upgraded_id, atoi(cells[11]));
        check_shop_state(cells, &player, &shop, &pool);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

int main(void) {
    RG_RUN(test_skill_shop_matches_godot);
    return rg_test_report();
}
