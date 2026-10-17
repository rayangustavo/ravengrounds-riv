#ifndef RG_UI_RACE_SELECT_H
#define RG_UI_RACE_SELECT_H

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

#endif /* RG_UI_RACE_SELECT_H */
