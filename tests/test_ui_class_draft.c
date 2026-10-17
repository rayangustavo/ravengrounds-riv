#include <string.h>

#include "tests/rg_test.h"
#include "ui/rg_ui_class_draft.h"

/*
 * The class draft kernel tracks a cursor over the rolled candidates and turns a
 * confirm into a pick; the gameplay layer owns the roll and the application of
 * the chosen class.
 */

static void init_clears_choices(void) {
    rg_ui_class_draft_t state;

    memset(&state, 0xAB, sizeof(state));
    rg_ui_class_draft_init(&state);
    RG_CHECK_EQ_INT(state.choice_count, 0);
    RG_CHECK_EQ_INT(state.selected, 0);
    RG_CHECK_EQ_INT(state.choice_ids[0], -1);
    RG_CHECK_EQ_INT(state.choice_ids[1], -1);
    RG_CHECK_EQ_INT(state.choice_ids[2], -1);
    RG_CHECK_EQ_INT(rg_ui_class_draft_selected_id(&state), -1);
}

static void set_choices_stores_ids_and_resets_cursor(void) {
    rg_ui_class_draft_t state;
    int ids[3] = {4, 1, 2};

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, 3);
    RG_CHECK_EQ_INT(state.choice_count, 3);
    RG_CHECK_EQ_INT(state.selected, 0);
    RG_CHECK_EQ_INT(rg_ui_class_draft_selected_id(&state), 4);

    state.selected = 2;
    rg_ui_class_draft_set_choices(&state, ids, 2); /* fewer choices resets the cursor */
    RG_CHECK_EQ_INT(state.choice_count, 2);
    RG_CHECK_EQ_INT(state.selected, 0);
    RG_CHECK_EQ_INT(state.choice_ids[2], -1);
}

static void set_choices_clamps_the_count(void) {
    rg_ui_class_draft_t state;
    int ids[5] = {0, 1, 2, 3, 4};

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, 5);
    RG_CHECK_EQ_INT(state.choice_count, RG_UI_CLASS_DRAFT_MAX);

    rg_ui_class_draft_set_choices(&state, ids, -3);
    RG_CHECK_EQ_INT(state.choice_count, 0);
    RG_CHECK_EQ_INT(rg_ui_class_draft_selected_id(&state), -1);
}

static void cursor_moves_with_left_right(void) {
    rg_ui_class_draft_t state;
    int ids[3] = {0, 1, 2};

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, 3);

    /* Left at the start is a no-op. */
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_LEFT), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(state.selected, 0);

    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_RIGHT), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(state.selected, 1);
    rg_ui_class_draft_handle(&state, RG_UI_ACTION_RIGHT);
    RG_CHECK_EQ_INT(state.selected, 2);
    /* Right past the end is a no-op. */
    rg_ui_class_draft_handle(&state, RG_UI_ACTION_RIGHT);
    RG_CHECK_EQ_INT(state.selected, 2);

    rg_ui_class_draft_handle(&state, RG_UI_ACTION_LEFT);
    RG_CHECK_EQ_INT(state.selected, 1);
}

static void confirm_picks_the_selected_class(void) {
    rg_ui_class_draft_t state;
    int ids[3] = {7, 3, 5};

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, 3);
    rg_ui_class_draft_handle(&state, RG_UI_ACTION_RIGHT);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_CONFIRM), RG_UI_CLASS_DRAFT_PICK);
    RG_CHECK_EQ_INT(rg_ui_class_draft_selected_id(&state), 3);

    /* Enter (fight) also picks, for parity with race select. */
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_FIGHT), RG_UI_CLASS_DRAFT_PICK);
}

static void confirm_without_choices_does_nothing(void) {
    rg_ui_class_draft_t state;

    rg_ui_class_draft_init(&state);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_CONFIRM), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_FIGHT), RG_UI_CLASS_DRAFT_NONE);
}

static void other_actions_are_ignored(void) {
    rg_ui_class_draft_t state;
    int ids[3] = {0, 1, 2};

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, 3);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_UP), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_DOWN), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(rg_ui_class_draft_handle(&state, RG_UI_ACTION_CANCEL), RG_UI_CLASS_DRAFT_NONE);
    RG_CHECK_EQ_INT(state.selected, 0);
}

int main(void) {
    RG_RUN(init_clears_choices);
    RG_RUN(set_choices_stores_ids_and_resets_cursor);
    RG_RUN(set_choices_clamps_the_count);
    RG_RUN(cursor_moves_with_left_right);
    RG_RUN(confirm_picks_the_selected_class);
    RG_RUN(confirm_without_choices_does_nothing);
    RG_RUN(other_actions_are_ignored);
    return rg_test_report();
}
