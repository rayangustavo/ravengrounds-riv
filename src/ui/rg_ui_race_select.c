#include "ui/rg_ui_race_select.h"

#include <stddef.h>

#include "ui/rg_ui_fx.h"
#include "ui/rg_ui_nav.h"

void rg_ui_race_select_init(rg_ui_race_select_t *state, const char *race_id) {
    int index = rg_race_get_index(race_id);
    int count = rg_ui_race_select_count();

    if (index < 0) {
        index = 0;
    }
    if (count > 0 && index >= count) {
        index = count - 1;
    }
    state->selected_index = index;
    state->modal_open = false;
    state->move_frame = RG_FX_NEVER;
    state->move_dir = 0;
    state->open_frame = RG_FX_NEVER;
}

int rg_ui_race_select_count(void) { return rg_race_count(); }

const rg_race_def_t *rg_ui_race_select_current(const rg_ui_race_select_t *state) {
    if (rg_ui_race_select_count() == 0) {
        return NULL;
    }
    return rg_race_get_by_index(state->selected_index);
}

void rg_ui_race_select_move(rg_ui_race_select_t *state, int delta) {
    rg_ui_nav_move(&state->selected_index, delta, rg_ui_race_select_count());
}

rg_ui_race_select_result_t rg_ui_race_select_handle(rg_ui_race_select_t *state,
                                                    rg_ui_action_t action) {
    switch (action) {
    case RG_UI_ACTION_UP:
    case RG_UI_ACTION_LEFT:
    case RG_UI_ACTION_PREV_PANEL:
        rg_ui_race_select_move(state, -1);
        return RG_UI_RACE_SELECT_STAY;
    case RG_UI_ACTION_DOWN:
    case RG_UI_ACTION_RIGHT:
    case RG_UI_ACTION_NEXT_PANEL:
        rg_ui_race_select_move(state, 1);
        return RG_UI_RACE_SELECT_STAY;
    case RG_UI_ACTION_CONFIRM:
    case RG_UI_ACTION_FIGHT:
        if (state->modal_open) {
            return RG_UI_RACE_SELECT_CONFIRM;
        }
        state->modal_open = true;
        return RG_UI_RACE_SELECT_STAY;
    case RG_UI_ACTION_CANCEL:
        if (state->modal_open) {
            state->modal_open = false;
            return RG_UI_RACE_SELECT_STAY;
        }
        return RG_UI_RACE_SELECT_BACK;
    case RG_UI_ACTION_SELL:
    case RG_UI_ACTION_NONE:
    default:
        return RG_UI_RACE_SELECT_STAY;
    }
}

void rg_ui_race_select_note_action(rg_ui_race_select_t *state, int previous_index,
                                   bool previous_open, uint64_t frame) {
    if (state->selected_index != previous_index) {
        state->move_dir = (state->selected_index > previous_index) ? 1 : -1;
        state->move_frame = frame;
    }
    if (state->modal_open != previous_open) {
        state->open_frame = frame;
    }
}
