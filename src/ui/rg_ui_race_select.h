#ifndef RG_UI_RACE_SELECT_H
#define RG_UI_RACE_SELECT_H

#include <stdint.h>

#include "core/rg_race.h"
#include "ui/rg_ui.h"

/*
 * Race selection. Mirrors the original `select_class.gd` (which is really race
 * selection): arrows move the selection, Enter opens the lore card, a second
 * Enter confirms the run, Esc closes the card or leaves for the menu.
 */

typedef enum {
    RG_UI_RACE_SELECT_STAY = 0,
    RG_UI_RACE_SELECT_CONFIRM, /* Start a run with the current race. */
    RG_UI_RACE_SELECT_BACK     /* Return to the menu. */
} rg_ui_race_select_result_t;

typedef struct {
    int selected_index;
    bool modal_open; /* The lore card is showing. */

    /*
     * Presentation stamps (ADR-0008): advanced on the update path, read by the
     * renderer, never gameplay and never the output card.
     */
    uint64_t move_frame; /* Frame the selection last moved (RG_FX_NEVER before). */
    int move_dir;        /* +1 down/right, -1 up/left, for the cursor's lean. */
    uint64_t open_frame; /* Frame the lore card was opened or closed. */
} rg_ui_race_select_t;

/* Initialises the selection from `race_id`, falling back to the original's
 * default (Human) when it is NULL or unknown. */
void rg_ui_race_select_init(rg_ui_race_select_t *state, const char *race_id);

int rg_ui_race_select_count(void);

/* The highlighted race, or NULL when the list is empty. */
const rg_race_def_t *rg_ui_race_select_current(const rg_ui_race_select_t *state);

/* Moves the selection by `delta`, clamped to the race list. */
void rg_ui_race_select_move(rg_ui_race_select_t *state, int delta);

/* Applies one abstract action, returning what the screen wants to do. */
rg_ui_race_select_result_t rg_ui_race_select_handle(rg_ui_race_select_t *state,
                                                    rg_ui_action_t action);

/*
 * Presentation stamp (ADR-0008). Call after `handle` with the cursor and card
 * state as they were *before* the action: when either changed, the matching
 * stamp is written so the renderer can lean the cursor and slide the card in.
 * Pure and deterministic; never read by `src/gameplay`.
 */
void rg_ui_race_select_note_action(rg_ui_race_select_t *state, int previous_index,
                                   bool previous_open, uint64_t frame);

#endif /* RG_UI_RACE_SELECT_H */
