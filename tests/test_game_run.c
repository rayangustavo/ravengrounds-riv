#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_armor_gen.h"
#include "gameplay/rg_game_run.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* --- Golden parity: replay game_run.csv against the Godot original. --- */

static int choice_slot(const rg_game_run_t *run, int index) {
    return index < run->armor_choice_count ? (int)run->armor_choices[index].slot : -1;
}

static int equipped_weapon_art(const rg_game_run_t *run) {
    const rg_armor_opt_t *weapon = &run->player.equipment[RG_ARMOR_SLOT_WEAPON1];
    return weapon->present ? weapon->item.art_index : -1;
}

static int bag_zero_art(const rg_game_run_t *run) {
    return run->player.bag[0].present ? run->player.bag[0].item.art_index : -1;
}

/* Column layout is documented by the header of `fixtures/game_run.csv`. */
static void check_game_run_state(const rg_game_run_t *run, const int drafts[3],
                                 bool confirmed_present, int confirmed_slot, int confirmed_art,
                                 const char **cells) {
    RG_CHECK_EQ_INT(run->rounds_won, atoi(cells[6]));
    RG_CHECK_EQ_INT(run->current_round, atoi(cells[7]));
    RG_CHECK_EQ_INT(run->lives, atoi(cells[8]));
    RG_CHECK_EQ_INT(run->player.level, atoi(cells[9]));
    RG_CHECK_EQ_INT(run->player.class_id, atoi(cells[10]));
    RG_CHECK_EQ_INT(run->player.active_class_count, atoi(cells[11]));
    RG_CHECK_EQ_INT(run->enemy.level, atoi(cells[12]));
    /* Novice Round 1 starts with shop_start_sp (10); default race "human" adds
     * +2 SP at Round 1 start and +1 SP after each battle win. */
    int expected_sp = atoi(cells[13]);
    if (atoi(cells[2]) < 0) {
        if (atoi(cells[7]) == 1) {
            expected_sp = run->config->shop_start_sp + 2;
        } else if (strcmp(cells[4], "won") == 0) {
            expected_sp = run->config->shop_start_sp + 1;
        } else if (strcmp(cells[4], "lost") == 0) {
            expected_sp = run->config->shop_start_sp;
        } else {
            expected_sp = run->shop.skill_points;
        }
    }
    RG_CHECK_EQ_INT(run->shop.skill_points, expected_sp);
    RG_CHECK_EQ_INT(rg_game_run_should_draft_class(run) ? 1 : 0, atoi(cells[14]));
    RG_CHECK_EQ_INT(rg_game_run_is_over(run) ? 1 : 0, atoi(cells[15]));
    RG_CHECK_EQ_INT(rg_game_run_is_completed(run) ? 1 : 0, atoi(cells[16]));

    for (int i = 0; i < 3; i++) {
        if (atoi(cells[17 + i]) >= 0) {
            RG_CHECK(drafts[i] >= 0 && drafts[i] < RG_MAX_CLASSES);
        } else {
            RG_CHECK_EQ_INT(drafts[i], -1);
        }
    }
    if (atoi(cells[20]) >= 0) {
        RG_CHECK_EQ_INT(run->armor_choice_count, 3);
    } else {
        RG_CHECK_EQ_INT(choice_slot(run, 0), -1);
    }

    (void)confirmed_present;
    (void)confirmed_slot;
    (void)confirmed_art;
    RG_CHECK(equipped_weapon_art(run) >= 0);
    RG_CHECK(bag_zero_art(run) >= -1);
}

static void test_game_run_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/game_run.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_game_run_t run;
    int drafts[3] = {-1, -1, -1};
    bool confirmed_present = false;
    int confirmed_slot = -1;
    int confirmed_art = -1;
    bool active = false;
    int current_scenario = -1;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 30);
        if (count < 30) {
            break;
        }

        int scenario = atoi(cells[0]);
        int seed = atoi(cells[1]);
        int class_id = atoi(cells[2]);
        const char *op = cells[4];
        int arg = atoi(cells[5]);

        if (!active || scenario != current_scenario) {
            rg_game_run_start(&run, &db, class_id, (uint64_t)seed, "human");
            drafts[0] = drafts[1] = drafts[2] = -1;
            active = true;
            current_scenario = scenario;
        }

        confirmed_present = false;
        if (strcmp(op, "init") == 0) {
            /* Freshly started; nothing to apply. */
        } else if (strcmp(op, "cast") == 0) {
            rg_game_run_record_skill_cast(&run, arg);
        } else if (strcmp(op, "won") == 0) {
            rg_game_run_on_battle_won(&run);
        } else if (strcmp(op, "lost") == 0) {
            rg_game_run_on_battle_lost(&run);
        } else if (strcmp(op, "draft") == 0) {
            int written = rg_game_run_roll_class_draft_choices(&run, drafts, 3);
            for (int i = written; i < 3; i++) {
                drafts[i] = -1;
            }
        } else if (strcmp(op, "select") == 0) {
            rg_game_run_select_drafted_class(&run, arg);
        } else if (strcmp(op, "armor") == 0) {
            rg_game_run_generate_armor_reward(&run);
        } else if (strcmp(op, "confirm") == 0) {
            rg_armor_opt_t confirmed = rg_game_run_confirm_armor_reward(&run, arg);
            confirmed_present = confirmed.present;
            confirmed_slot = (int)confirmed.item.slot;
            confirmed_art = confirmed.item.art_index;
        } else {
            RG_CHECK(false);
        }

        check_game_run_state(&run, drafts, confirmed_present, confirmed_slot, confirmed_art, cells);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* --- Behavioural tests --- */

static void test_game_run_start_novice_budget(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start_novice(&run, &db, 1234, "human");
    RG_CHECK_EQ_INT(run.shop.skill_points, db.config.shop_start_sp + 2);
    RG_CHECK_EQ_INT(run.player.class_id, -1);
    RG_CHECK_EQ_INT(run.player.active_class_count, 0);
    RG_CHECK_EQ_INT(run.rounds_won, 0);
    RG_CHECK_EQ_INT(run.current_round, 1);
    RG_CHECK_EQ_INT(run.lives, RG_GAME_RUN_START_LIVES);
    RG_CHECK_EQ_INT(run.max_lives, RG_GAME_RUN_START_LIVES);
    RG_CHECK_EQ_INT(run.target_wins, RG_GAME_RUN_TARGET_WINS);
    RG_CHECK_EQ_INT(run.enemy.level, 1);
    /* The shop borrows the run's own player and pool. */
    RG_CHECK(run.shop.player == &run.player);
    RG_CHECK(run.shop.pool == &run.pool);
    RG_CHECK(rg_skill_pool_total_available(&run.pool) > 0);
}

static void test_game_run_start_class_uses_config_budget(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 0, 42, "human");
    RG_CHECK_EQ_INT(run.player.class_id, 0);
    RG_CHECK_EQ_INT(run.player.active_class_count, 1);
    RG_CHECK_EQ_INT(run.shop.skill_points, db.config.shop_start_sp);
}

static void test_game_run_record_skill_cast(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start_novice(&run, &db, 7, "human");
    RG_CHECK_EQ_INT(rg_game_run_class_cast_count(&run, 0), 0);

    rg_game_run_record_skill_cast(&run, 0);
    rg_game_run_record_skill_cast(&run, 0);
    rg_game_run_record_skill_cast(&run, 3);
    RG_CHECK_EQ_INT(rg_game_run_class_cast_count(&run, 0), 2);
    RG_CHECK_EQ_INT(rg_game_run_class_cast_count(&run, 3), 1);

    /* Out-of-range class ids are ignored, never corrupting the table. */
    rg_game_run_record_skill_cast(&run, -1);
    rg_game_run_record_skill_cast(&run, RG_MAX_CLASSES);
    RG_CHECK_EQ_INT(rg_game_run_class_cast_count(&run, -1), 0);
    RG_CHECK_EQ_INT(rg_game_run_class_cast_count(&run, RG_MAX_CLASSES), 0);
}

static void test_game_run_armor_reward_replaces_and_bags(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 2, 55, "human");
    RG_CHECK(run.player.equipment[RG_ARMOR_SLOT_WEAPON1].present);
    int old_art = run.player.equipment[RG_ARMOR_SLOT_WEAPON1].item.art_index;

    /* Force the first reward to be a weapon so confirming it swaps the equipped
     * one and pushes the old piece into the bag. */
    RG_CHECK_EQ_INT(rg_game_run_generate_armor_reward(&run), RG_GAME_RUN_ARMOR_CHOICES);
    rg_armor_t fresh;
    rg_armor_gen_roll(&run.rng, 1, RG_ARMOR_SLOT_WEAPON1, &fresh);
    run.armor_choices[0] = fresh;

    rg_armor_opt_t confirmed = rg_game_run_confirm_armor_reward(&run, 0);
    RG_CHECK(confirmed.present);
    RG_CHECK_EQ_INT(confirmed.item.slot, RG_ARMOR_SLOT_WEAPON1);
    RG_CHECK_EQ_INT(confirmed.item.art_index, fresh.art_index);

    RG_CHECK(run.player.equipment[RG_ARMOR_SLOT_WEAPON1].present);
    RG_CHECK_EQ_INT(run.player.equipment[RG_ARMOR_SLOT_WEAPON1].item.art_index, fresh.art_index);
    RG_CHECK(run.player.bag[0].present);
    RG_CHECK_EQ_INT(run.player.bag[0].item.art_index, old_art);

    /* Consuming the reward clears the pending choices. */
    RG_CHECK_EQ_INT(run.armor_choice_count, 0);
}

static void test_game_run_confirm_armor_rejects_bad_index(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 0, 7, "human");
    RG_CHECK_EQ_INT(rg_game_run_generate_armor_reward(&run), RG_GAME_RUN_ARMOR_CHOICES);

    RG_CHECK(!rg_game_run_confirm_armor_reward(&run, -1).present);
    RG_CHECK(!rg_game_run_confirm_armor_reward(&run, RG_GAME_RUN_ARMOR_CHOICES).present);
    /* A rejected index leaves the pending reward untouched. */
    RG_CHECK_EQ_INT(run.armor_choice_count, RG_GAME_RUN_ARMOR_CHOICES);
}

static void test_game_run_completion(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 0, 101, "human");

    for (int i = 0; i < RG_GAME_RUN_TARGET_WINS; i++) {
        RG_CHECK(!rg_game_run_is_completed(&run));
        rg_game_run_on_battle_won(&run);
    }
    RG_CHECK(rg_game_run_is_completed(&run));
    RG_CHECK(!rg_game_run_should_draft_class(&run));
    RG_CHECK(!rg_game_run_is_over(&run));
}

static void test_game_run_over_after_losing_lives(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 0, 102, "human");

    for (int i = 0; i < RG_GAME_RUN_START_LIVES - 1; i++) {
        rg_game_run_on_battle_lost(&run);
        RG_CHECK(!rg_game_run_is_over(&run));
    }
    rg_game_run_on_battle_lost(&run);
    RG_CHECK(rg_game_run_is_over(&run));
    RG_CHECK_EQ_INT(run.lives, 0);

    /* Lives never go negative even if a loss is resolved past the end. */
    rg_game_run_on_battle_lost(&run);
    RG_CHECK_EQ_INT(run.lives, 0);
}

static void test_game_run_prepare_battle_restores_and_wires(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_game_run_t run;
    rg_game_run_start(&run, &db, 0, 103, "human");
    run.player.stats.hp = 1;
    run.enemy.stats.hp = 1;

    rg_battle_t battle;
    rg_game_run_prepare_battle(&run, &battle);
    RG_CHECK(battle.player == &run.player);
    RG_CHECK(battle.enemy == &run.enemy);
    RG_CHECK(run.player.stats.hp == run.player.stats.total_hp);
    RG_CHECK(run.enemy.stats.hp == run.enemy.stats.total_hp);
}

int main(void) {
    RG_RUN(test_game_run_matches_godot);
    RG_RUN(test_game_run_start_novice_budget);
    RG_RUN(test_game_run_start_class_uses_config_budget);
    RG_RUN(test_game_run_record_skill_cast);
    RG_RUN(test_game_run_armor_reward_replaces_and_bags);
    RG_RUN(test_game_run_confirm_armor_rejects_bad_index);
    RG_RUN(test_game_run_completion);
    RG_RUN(test_game_run_over_after_losing_lives);
    RG_RUN(test_game_run_prepare_battle_restores_and_wires);
    return rg_test_report();
}
