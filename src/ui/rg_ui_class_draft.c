#include "ui/rg_ui_class_draft.h"

#include <stddef.h>

#include "ui/rg_ui_fx.h"

void rg_ui_class_draft_init(rg_ui_class_draft_t *state) {
    int i;

    state->choice_count = 0;
    state->selected = 0;
    for (i = 0; i < RG_UI_CLASS_DRAFT_MAX; i++) {
        state->choice_ids[i] = -1;
    }
    state->move_frame = RG_FX_NEVER;
    state->move_dir = 0;
    state->enter_frame = RG_FX_NEVER;
    state->confirm_frame = RG_FX_NEVER;
}

void rg_ui_class_draft_set_choices(rg_ui_class_draft_t *state, const int *ids, int count) {
    int i;

    if (count < 0) {
        count = 0;
    }
    if (count > RG_UI_CLASS_DRAFT_MAX) {
        count = RG_UI_CLASS_DRAFT_MAX;
    }

    state->selected = 0;
    state->choice_count = count;
    for (i = 0; i < RG_UI_CLASS_DRAFT_MAX; i++) {
        state->choice_ids[i] = (i < count && ids != NULL) ? ids[i] : -1;
    }
}

int rg_ui_class_draft_selected_id(const rg_ui_class_draft_t *state) {
    if (state->choice_count <= 0) {
        return -1;
    }
    return state->choice_ids[state->selected];
}

rg_ui_class_draft_result_t rg_ui_class_draft_handle(rg_ui_class_draft_t *state,
                                                    rg_ui_action_t action) {
    switch (action) {
    case RG_UI_ACTION_LEFT:
        if (state->selected > 0) {
            state->selected--;
        }
        break;
    case RG_UI_ACTION_RIGHT:
        if (state->selected + 1 < state->choice_count) {
            state->selected++;
        }
        break;
    case RG_UI_ACTION_CONFIRM:
    case RG_UI_ACTION_FIGHT:
        if (rg_ui_class_draft_selected_id(state) >= 0) {
            return RG_UI_CLASS_DRAFT_PICK;
        }
        break;
    default:
        break;
    }
    return RG_UI_CLASS_DRAFT_NONE;
}

void rg_ui_class_draft_enter(rg_ui_class_draft_t *state, uint64_t frame) {
    state->enter_frame = frame;
}

void rg_ui_class_draft_note_action(rg_ui_class_draft_t *state, int previous_selected,
                                   rg_ui_class_draft_result_t result, uint64_t frame) {
    if (result == RG_UI_CLASS_DRAFT_PICK) {
        state->confirm_frame = frame;
        return;
    }
    if (state->selected != previous_selected) {
        state->move_dir = (state->selected > previous_selected) ? 1 : -1;
        state->move_frame = frame;
    }
}
