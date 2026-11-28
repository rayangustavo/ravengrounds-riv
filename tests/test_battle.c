#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_battle.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Scenarios mirror gen_fixtures.gd BATTLE_SCENARIOS (same seeds, classes and
 * builds), which in turn mirror the original unit tests. */
typedef struct {
    int seed;
    int class_id;
    int enemy_level;
    int build[3];
} battle_scenario_t;

static const battle_scenario_t SCENARIOS[] = {
    {30, 0, 1, {5, -1, -1}}, {31, 0, 1, {5, 1, -1}},  {33, 2, 1, {8, 2, -1}},
    {42, 2, 1, {8, -1, -1}}, {30, 0, 5, {5, -1, -1}}, {33, 2, 4, {8, 2, -1}},
};
#define SCENARIO_COUNT ((int)(sizeof(SCENARIOS) / sizeof(SCENARIOS[0])))

static void setup_scenario(int index, rg_database_t *db, rg_player_t *player, rg_enemy_t *enemy,
                           rg_battle_t *battle) {
    const battle_scenario_t *scenario = &SCENARIOS[index];
    rg_rng_t rng;
    rg_rng_seed(&rng, (uint64_t)scenario->seed);

    rg_player_create(player, rg_database_get_class(db, scenario->class_id), db, &rng);
    for (int i = 0; i < 3; i++) {
        const rg_skill_def_t *skill =
            scenario->build[i] >= 0 ? rg_database_get_skill(db, scenario->build[i]) : NULL;
        rg_player_set_skill(player, i, skill);
    }

    rg_enemy_create(enemy, &rng, scenario->enemy_level, &db->config, db);
    rg_battle_init(battle, player, enemy, &db->config);
}

static int parse_skill_casts(const char *text, int out[RG_BATTLE_MAX_SKILL_CASTS]) {
    if (text == NULL || *text == '\0') {
        return 0;
    }
    int count = 0;
    const char *cursor = text;
    while (*cursor != '\0' && count < RG_BATTLE_MAX_SKILL_CASTS) {
        out[count++] = atoi(cursor);
        const char *bar = strchr(cursor, '|');
        if (bar == NULL) {
            break;
        }
        cursor = bar + 1;
    }
    return count;
}

static void check_turn_row(const rg_battle_t *battle, const rg_turn_result_t *result,
                           const char *const *cells) {
    RG_CHECK_EQ_INT(result->turn_number, atoi(cells[3]));
    RG_CHECK_EQ_INT((int)result->outcome, atoi(cells[4]));
    RG_CHECK_EQ_INT(result->actions_taken, atoi(cells[5]));
    RG_CHECK_NEAR(rg_fx_to_double(result->player_damage), strtod(cells[6], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(result->enemy_damage), strtod(cells[7], NULL), 0.01);

    RG_CHECK_NEAR(rg_fx_to_double(battle->player->stats.hp), strtod(cells[8], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->player->stats.total_hp), strtod(cells[9], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->player->stats.mp), strtod(cells[10], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->enemy->stats.hp), strtod(cells[11], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->enemy->stats.total_hp), strtod(cells[12], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->enemy->stats.mp), strtod(cells[13], NULL), 0.01);

    RG_CHECK_EQ_INT(battle->player_status.burn_stacks, atoi(cells[14]));
    RG_CHECK_EQ_INT(battle->enemy_status.burn_stacks, atoi(cells[15]));
    RG_CHECK_EQ_INT(battle->player_status.poison_stacks, atoi(cells[16]));
    RG_CHECK_EQ_INT(battle->enemy_status.poison_stacks, atoi(cells[17]));
    RG_CHECK_EQ_INT(battle->player_status.bleed_stacks, atoi(cells[18]));
    RG_CHECK_EQ_INT(battle->enemy_status.bleed_stacks, atoi(cells[19]));
    RG_CHECK_NEAR(rg_fx_to_double(battle->player_status.shield_value), strtod(cells[20], NULL),
                  0.01);
    RG_CHECK_NEAR(rg_fx_to_double(battle->enemy_status.shield_value), strtod(cells[21], NULL),
                  0.01);
    RG_CHECK_EQ_INT(battle->player_status.vulnerable_turns, atoi(cells[22]));
    RG_CHECK_EQ_INT(battle->enemy_status.vulnerable_turns, atoi(cells[23]));
    RG_CHECK_EQ_INT(battle->player_status.weak_turns, atoi(cells[24]));
    RG_CHECK_EQ_INT(battle->enemy_status.weak_turns, atoi(cells[25]));

    int expected_casts[RG_BATTLE_MAX_SKILL_CASTS];
    int expected_count = parse_skill_casts(cells[26], expected_casts);
    RG_CHECK_EQ_INT(result->skill_cast_count, expected_count);
    for (int i = 0; i < expected_count && i < result->skill_cast_count; i++) {
        RG_CHECK_EQ_INT(result->skill_casts[i], expected_casts[i]);
    }
}

static void check_event_row(const rg_turn_result_t *result, const char *const *cells) {
    int index = atoi(cells[3]);
    RG_CHECK(index >= 0 && index < result->damage_event_count);
    if (index < 0 || index >= result->damage_event_count) {
        return;
    }
    const rg_damage_event_t *event = &result->damage_events[index];
    RG_CHECK_STR_EQ(event->target, cells[4]);
    RG_CHECK_STR_EQ(event->type, cells[5]);
    RG_CHECK_NEAR(rg_fx_to_double(event->amount), strtod(cells[6], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(event->absorbed), strtod(cells[7], NULL), 0.01);
    RG_CHECK_NEAR(rg_fx_to_double(event->hp_damage), strtod(cells[8], NULL), 0.01);
}

/* Replays the full Godot battle transcript: every turn's numeric result,
 * status stacks, final HP/MP and damage events must match 1:1. */
static void test_battle_transcript_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/battle_transcript.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    rg_turn_result_t result;
    memset(&result, 0, sizeof(result));

    int current_scenario = -1;
    bool have_result = false;
    int events_seen = 0;
    int turn_rows = 0;

    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 9);
        if (count < 9) {
            break;
        }

        if (strcmp(cells[0], "turn") == 0) {
            RG_CHECK(count >= 27);
            if (count < 27) {
                break;
            }
            if (have_result) {
                RG_CHECK_EQ_INT(events_seen, result.damage_event_count);
            }

            int scenario = atoi(cells[1]);
            RG_CHECK(scenario >= 0 && scenario < SCENARIO_COUNT);
            if (scenario < 0 || scenario >= SCENARIO_COUNT) {
                break;
            }
            if (scenario != current_scenario) {
                setup_scenario(scenario, &db, &player, &enemy, &battle);
                current_scenario = scenario;
            }

            rg_battle_execute_turn(&battle, &result);
            have_result = true;
            events_seen = 0;
            check_turn_row(&battle, &result, cells);
            turn_rows++;
        } else if (strcmp(cells[0], "event") == 0) {
            RG_CHECK(have_result);
            check_event_row(&result, cells);
            events_seen++;
        } else {
            RG_CHECK(false);
            break;
        }
    }

    if (have_result) {
        RG_CHECK_EQ_INT(events_seen, result.damage_event_count);
    }
    RG_CHECK(turn_rows > 0);
    rg_fixture_free(&fixture);
}

/* Mirrors tests/unit/test_battle_simulation.gd: a battle starts open and runs
 * to a decisive outcome. */
static void test_battle_runs_to_completion(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);
    RG_CHECK(!rg_battle_is_over(&battle));

    rg_turn_result_t result;
    rg_battle_execute_turn(&battle, &result);
    RG_CHECK_EQ_INT(result.turn_number, 1);
    RG_CHECK(result.actions_taken > 0);

    RG_CHECK(rg_battle_run_to_completion(&battle, 50, &result));
    RG_CHECK(rg_battle_is_over(&battle));
    RG_CHECK(result.outcome == RG_BATTLE_PLAYER_WON || result.outcome == RG_BATTLE_ENEMY_WON);
}

/* Rotation preview helpers mirror the original. */
static void test_battle_rotation_helpers(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);

    RG_CHECK_EQ_INT(rg_battle_player_rotation_size(&battle),
                    rg_player_unlocked_build_slots(&player));
    RG_CHECK_EQ_INT(rg_battle_enemy_rotation_size(&battle), rg_enemy_unlocked_build_slots(&enemy));
    RG_CHECK(rg_battle_player_next_skill(&battle) != NULL);
    RG_CHECK(rg_battle_enemy_next_skill(&battle) != NULL);
}

int main(void) {
    RG_RUN(test_battle_transcript_matches_godot);
    RG_RUN(test_battle_runs_to_completion);
    RG_RUN(test_battle_rotation_helpers);
    return rg_test_report();
}
