#ifndef RG_UI_CLASS_DRAFT_H
#define RG_UI_CLASS_DRAFT_H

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
} rg_ui_class_draft_t;

void rg_ui_class_draft_init(rg_ui_class_draft_t *state);

/* Copies at most `RG_UI_CLASS_DRAFT_MAX` candidate ids and resets the cursor. */
void rg_ui_class_draft_set_choices(rg_ui_class_draft_t *state, const int *ids, int count);

/* The selected class id, or -1 when there are no choices. */
int rg_ui_class_draft_selected_id(const rg_ui_class_draft_t *state);

/* LEFT/RIGHT move the cursor; confirm (Z / Enter / Space) picks. */
rg_ui_class_draft_result_t rg_ui_class_draft_handle(rg_ui_class_draft_t *state,
                                                    rg_ui_action_t action);

#endif /* RG_UI_CLASS_DRAFT_H */
