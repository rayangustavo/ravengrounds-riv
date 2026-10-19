#ifndef RG_UI_CLASS_DRAFT_H
#define RG_UI_CLASS_DRAFT_H

#include <stdint.h>

#include "ui/rg_ui.h"

/*
 * Class draft screen kernel. The gameplay layer rolls the candidate class ids
 * (`rg_game_run_roll_class_draft_choices`); this kernel only tracks which card
 * is selected and turns a confirm into a pick. It never mutates gameplay
 * (ADR-0007).
 */

#define RG_UI_CLASS_DRAFT_MAX 3

typedef enum {
    RG_UI_CLASS_DRAFT_NONE = 0,
    RG_UI_CLASS_DRAFT_PICK /* confirm the selected class */
} rg_ui_class_draft_result_t;

typedef struct {
    int choice_ids[RG_UI_CLASS_DRAFT_MAX];
    int choice_count;
    int selected;

    /*
     * Presentation stamps (ADR-0008): written on the update path and read only
     * by the renderer, never gameplay nor the output card.
     */
    uint64_t move_frame;    /* frame the cursor last moved (RG_FX_NEVER before) */
    int move_dir;           /* +1 right, -1 left, for the card's lean */
    uint64_t enter_frame;   /* frame the screen was entered (RG_FX_NEVER) */
    uint64_t confirm_frame; /* frame a class was picked (RG_FX_NEVER) */
} rg_ui_class_draft_t;

void rg_ui_class_draft_init(rg_ui_class_draft_t *state);

/* Copies at most `RG_UI_CLASS_DRAFT_MAX` candidate ids and resets the cursor. */
void rg_ui_class_draft_set_choices(rg_ui_class_draft_t *state, const int *ids, int count);

/* The selected class id, or -1 when there are no choices. */
int rg_ui_class_draft_selected_id(const rg_ui_class_draft_t *state);

/* LEFT/RIGHT move the cursor; confirm (Z / Enter / Space) picks. */
rg_ui_class_draft_result_t rg_ui_class_draft_handle(rg_ui_class_draft_t *state,
                                                    rg_ui_action_t action);

/* Marks the frame the screen became active, so the cards can slide in. */
void rg_ui_class_draft_enter(rg_ui_class_draft_t *state, uint64_t frame);

/*
 * Presentation stamps (ADR-0008). Call after `handle` with the cursor it had
 * *before* the action and the result it returned: a move stamps `move_frame`
 * and a pick stamps `confirm_frame`. Pure and deterministic; never read by
 * `src/gameplay`.
 */
void rg_ui_class_draft_note_action(rg_ui_class_draft_t *state, int previous_selected,
                                   rg_ui_class_draft_result_t result, uint64_t frame);

#endif /* RG_UI_CLASS_DRAFT_H */
