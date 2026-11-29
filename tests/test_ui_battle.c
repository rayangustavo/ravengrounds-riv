#include <string.h>

#include "gameplay/rg_battle.h"
#include "tests/rg_test.h"
#include "ui/rg_ui_battle.h"

/*
 * The battle kernel is a tiny presentation state machine: a confirm press
 * resolves a turn, and once the battle is over the same press dismisses the
 * overlay. It never touches gameplay, so it is tested with synthetic results.
 */

static rg_turn_result_t sample_result(int turn_number, rg_battle_outcome_t outcome) {
    rg_turn_result_t result;

    memset(&result, 0, sizeof(result));
    result.turn_number = turn_number;
    result.outcome = outcome;
    result.actions_taken = 2;
    result.player_damage = 12;
    result.enemy_damage = 7;
    result.damage_event_count = 1;
    result.skill_cast_count = 1;
    result.skill_casts[0] = 3;
    return result;
}

static void init_clears_state(void) {
    rg_ui_battle_t state;

    memset(&state, 0xAB, sizeof(state));
    rg_ui_battle_init(&state);
    RG_CHECK(!state.overlay_open);
    RG_CHECK(!state.has_result);
    RG_CHECK_EQ_INT(state.last_result.turn_number, 0);
    RG_CHECK_EQ_INT(state.last_result.outcome, RG_BATTLE_IN_PROGRESS);
    RG_CHECK_EQ_INT(state.last_result.damage_event_count, 0);
    RG_CHECK_EQ_INT(state.last_result.skill_cast_count, 0);
}

static void confirm_resolves_a_turn(void) {
    rg_ui_battle_t state;

    rg_ui_battle_init(&state);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_CONFIRM, false).kind,
                    RG_UI_BATTLE_COMMAND_EXECUTE_TURN);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_FIGHT, false).kind,
                    RG_UI_BATTLE_COMMAND_EXECUTE_TURN);
    RG_CHECK(!state.overlay_open);
}

static void other_actions_do_nothing(void) {
    rg_ui_battle_t state;

    rg_ui_battle_init(&state);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_UP, false).kind,
                    RG_UI_BATTLE_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_LEFT, false).kind,
                    RG_UI_BATTLE_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_NONE, false).kind,
                    RG_UI_BATTLE_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_CANCEL, false).kind,
                    RG_UI_BATTLE_COMMAND_NONE);
    RG_CHECK(!state.overlay_open);
}

static void finished_battle_opens_the_overlay(void) {
    rg_ui_battle_t state;

    rg_ui_battle_init(&state);

    /* A confirm on an already-over battle surfaces the overlay, once. */
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_CONFIRM, true).kind,
                    RG_UI_BATTLE_COMMAND_CONTINUE);
    RG_CHECK(state.overlay_open);

    /* The next confirm dismisses it and continues. */
    RG_CHECK_EQ_INT(rg_ui_battle_handle(&state, RG_UI_ACTION_FIGHT, true).kind,
                    RG_UI_BATTLE_COMMAND_CONTINUE);
    RG_CHECK(!state.overlay_open);
}

static void record_stores_the_last_turn(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result = sample_result(4, RG_BATTLE_IN_PROGRESS);

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, &result, false, RG_FX_NEVER);
    RG_CHECK(state.has_result);
    RG_CHECK(!state.overlay_open);
    RG_CHECK_EQ_INT(state.last_result.turn_number, 4);
    RG_CHECK_EQ_INT(state.last_result.player_damage, 12);
    RG_CHECK_EQ_INT(state.last_result.enemy_damage, 7);
    RG_CHECK_EQ_INT(state.last_result.skill_cast_count, 1);
    RG_CHECK_EQ_INT(state.last_result.skill_casts[0], 3);
}

static void record_opens_overlay_when_over(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result = sample_result(9, RG_BATTLE_PLAYER_WON);

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, &result, true, RG_FX_NEVER);
    RG_CHECK(state.has_result);
    RG_CHECK(state.overlay_open);
    RG_CHECK_EQ_INT(state.last_result.outcome, RG_BATTLE_PLAYER_WON);
}

static void record_tolerates_a_null_result(void) {
    rg_ui_battle_t state;

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, NULL, true, RG_FX_NEVER);
    RG_CHECK(!state.has_result);
    RG_CHECK(state.overlay_open);
}

static void format_event_reads_target_type_and_absorb(void) {
    rg_damage_event_t event;
    char buf[48];

    memset(&event, 0, sizeof(event));
    strcpy(event.target, "enemy");
    strcpy(event.type, "physical");
    event.hp_damage = rg_fx_from_double(12.0);
    RG_CHECK_EQ_INT(rg_ui_battle_format_event(buf, (int)sizeof(buf), &event), 16);
    RG_CHECK_STR_EQ(buf, "FOE -12 physical");

    /* A hit the player took, with part of it absorbed. */
    memset(&event, 0, sizeof(event));
    strcpy(event.target, "player");
    strcpy(event.type, "magic");
    event.hp_damage = rg_fx_from_double(7.0);
    event.absorbed = rg_fx_from_double(3.0);
    RG_CHECK_EQ_INT(rg_ui_battle_format_event(buf, (int)sizeof(buf), &event), 17);
    RG_CHECK_STR_EQ(buf, "YOU -7 magic (+3)");
}

static void format_event_handles_edges(void) {
    rg_damage_event_t event;
    char buf[48];

    memset(&event, 0, sizeof(event));
    strcpy(event.target, "enemy");
    strcpy(event.type, "burn");
    event.hp_damage = rg_fx_from_double(4.0);

    RG_CHECK_EQ_INT(rg_ui_battle_format_event(buf, 0, &event), 0);
    /* Truncates but still NUL-terminates and reports the full length. */
    RG_CHECK_EQ_INT(rg_ui_battle_format_event(buf, 4, &event), 11);
    RG_CHECK_STR_EQ(buf, "FOE");
    RG_CHECK_EQ_INT(rg_ui_battle_format_event(buf, (int)sizeof(buf), NULL), 0);
    RG_CHECK_STR_EQ(buf, "");
}

static void format_and_float_track_crit_and_fatigue(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result;
    char buf[48];

    rg_ui_battle_init(&state);
    memset(&result, 0, sizeof(result));
    result.damage_event_count = 2;

    strcpy(result.damage_events[0].target, "enemy");
    strcpy(result.damage_events[0].type, "physical");
    result.damage_events[0].hp_damage = rg_fx_from_double(18.0);
    result.damage_events[0].is_crit = true;

    strcpy(result.damage_events[1].target, "player");
    strcpy(result.damage_events[1].type, "fatigue");
    result.damage_events[1].hp_damage = rg_fx_from_double(10.0);

    rg_ui_battle_format_event(buf, (int)sizeof(buf), &result.damage_events[0]);
    RG_CHECK_STR_EQ(buf, "FOE -18! physical");

    rg_ui_battle_format_event(buf, (int)sizeof(buf), &result.damage_events[1]);
    RG_CHECK_STR_EQ(buf, "YOU -10 FTG");

    rg_ui_battle_record(&state, &result, false, 10);
    rg_ui_battle_animate(&state, NULL, 10);
    RG_CHECK(state.floats[0].active);
    RG_CHECK(state.floats[0].is_crit);
    RG_CHECK(!state.floats[0].is_fatigue);
    RG_CHECK(state.floats[1].active);
    RG_CHECK(!state.floats[1].is_crit);
    RG_CHECK(state.floats[1].is_fatigue);
}

int main(void) {
    RG_RUN(init_clears_state);
    RG_RUN(confirm_resolves_a_turn);
    RG_RUN(other_actions_do_nothing);
    RG_RUN(finished_battle_opens_the_overlay);
    RG_RUN(record_stores_the_last_turn);
    RG_RUN(record_opens_overlay_when_over);
    RG_RUN(record_tolerates_a_null_result);
    RG_RUN(format_event_reads_target_type_and_absorb);
    RG_RUN(format_event_handles_edges);
    RG_RUN(format_and_float_track_crit_and_fatigue);
    return rg_test_report();
}
