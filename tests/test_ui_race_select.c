#include "tests/rg_test.h"
#include "ui/rg_ui_race_select.h"

static void init_uses_the_race_id_or_defaults(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "orc");
    RG_CHECK_EQ_INT(state.selected_index, rg_race_get_index("orc"));
    RG_CHECK_EQ_INT(state.selected_index, 4);
    RG_CHECK(!state.modal_open);

    rg_ui_race_select_init(&state, NULL);
    RG_CHECK_EQ_INT(state.selected_index, rg_race_get_index("human"));

    rg_ui_race_select_init(&state, "not-a-race");
    RG_CHECK_EQ_INT(state.selected_index, rg_race_get_index("human"));
}

static void current_tracks_the_selection(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "human");
    RG_CHECK_EQ_INT(rg_ui_race_select_count(), RG_RACE_COUNT);

    rg_ui_race_select_move(&state, 2);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "orc");
}

static void move_clamps_to_the_list(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    rg_ui_race_select_move(&state, -99);
    RG_CHECK_EQ_INT(state.selected_index, 0);

    rg_ui_race_select_move(&state, 99);
    RG_CHECK_EQ_INT(state.selected_index, rg_ui_race_select_count() - 1);
}

static void arrows_move_the_selection(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_RIGHT), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "elf");

    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_LEFT), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "human");

    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_UP), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "dwarf");

    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_DOWN), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "human");
}

static void confirm_opens_the_card_then_starts(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "orc");
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_CONFIRM), RG_UI_RACE_SELECT_STAY);
    RG_CHECK(state.modal_open);

    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_CONFIRM),
                    RG_UI_RACE_SELECT_CONFIRM);
}

static void cancel_closes_the_card_then_goes_back(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_CANCEL), RG_UI_RACE_SELECT_BACK);

    state.modal_open = true;
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_CANCEL), RG_UI_RACE_SELECT_STAY);
    RG_CHECK(!state.modal_open);
}

static void unrelated_actions_are_ignored(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_NONE), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_SELL), RG_UI_RACE_SELECT_STAY);
    RG_CHECK_STR_EQ(rg_ui_race_select_current(&state)->id, "human");
}

static void fight_also_confirms(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_FIGHT), RG_UI_RACE_SELECT_STAY);
    RG_CHECK(state.modal_open);
    RG_CHECK_EQ_INT(rg_ui_race_select_handle(&state, RG_UI_ACTION_FIGHT),
                    RG_UI_RACE_SELECT_CONFIRM);
}

int main(void) {
    RG_RUN(init_uses_the_race_id_or_defaults);
    RG_RUN(current_tracks_the_selection);
    RG_RUN(move_clamps_to_the_list);
    RG_RUN(arrows_move_the_selection);
    RG_RUN(confirm_opens_the_card_then_starts);
    RG_RUN(fight_also_confirms);
    RG_RUN(cancel_closes_the_card_then_goes_back);
    RG_RUN(unrelated_actions_are_ignored);
    return rg_test_report();
}
