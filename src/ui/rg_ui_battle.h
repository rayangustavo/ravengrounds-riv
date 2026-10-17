#ifndef RG_UI_BATTLE_H
#define RG_UI_BATTLE_H

#include <stdbool.h>

#include "gameplay/rg_battle.h"
#include "ui/rg_ui.h"

/*
 * Battle screen kernel. The turn itself is resolved by `rg_battle_execute_turn`;
 * this kernel only decides what the confirm key means (resolve the next turn, or
 * dismiss the outcome overlay) and keeps the last resolved turn for the combat
 * read-out. It owns presentation state only and never touches gameplay
 * (ADR-0007).
 */

typedef enum {
    RG_UI_BATTLE_COMMAND_NONE = 0,
    RG_UI_BATTLE_COMMAND_EXECUTE_TURN, /* resolve the next turn */
    RG_UI_BATTLE_COMMAND_CONTINUE      /* leave the battle after the outcome overlay */
} rg_ui_battle_command_kind_t;

typedef struct {
    rg_ui_battle_command_kind_t kind;
} rg_ui_battle_command_t;

typedef struct {
    bool overlay_open; /* the victory/defeat overlay is up */
    bool has_result;   /* `last_result` holds a resolved turn */
    rg_turn_result_t last_result;
} rg_ui_battle_t;

void rg_ui_battle_init(rg_ui_battle_t *state);

/* Maps a confirm/fight press to a command. `battle_over` opens the overlay the
 * first time the battle is found finished. */
rg_ui_battle_command_t rg_ui_battle_handle(rg_ui_battle_t *state, rg_ui_action_t action,
                                           bool battle_over);

/* Stores a resolved turn for display and opens the overlay when it ended the
 * battle. */
void rg_ui_battle_record(rg_ui_battle_t *state, const rg_turn_result_t *result, bool battle_over);

#endif /* RG_UI_BATTLE_H */
