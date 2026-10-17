#include "ui/rg_ui_battle.h"

static void rg_ui_battle_no_result(rg_ui_battle_t *state) {
    state->has_result = false;
    state->last_result.turn_number = 0;
    state->last_result.outcome = RG_BATTLE_IN_PROGRESS;
    state->last_result.actions_taken = 0;
    state->last_result.player_damage = 0;
    state->last_result.enemy_damage = 0;
    state->last_result.damage_event_count = 0;
    state->last_result.skill_cast_count = 0;
}

void rg_ui_battle_init(rg_ui_battle_t *state) {
    state->overlay_open = false;
    rg_ui_battle_no_result(state);
}

rg_ui_battle_command_t rg_ui_battle_handle(rg_ui_battle_t *state, rg_ui_action_t action,
                                           bool battle_over) {
    rg_ui_battle_command_t command;

    command.kind = RG_UI_BATTLE_COMMAND_NONE;

    if (action != RG_UI_ACTION_CONFIRM && action != RG_UI_ACTION_FIGHT) {
        return command;
    }

    if (state->overlay_open) {
        state->overlay_open = false;
        command.kind = RG_UI_BATTLE_COMMAND_CONTINUE;
        return command;
    }

    if (battle_over) {
        state->overlay_open = true;
        command.kind = RG_UI_BATTLE_COMMAND_CONTINUE;
        return command;
    }

    command.kind = RG_UI_BATTLE_COMMAND_EXECUTE_TURN;
    return command;
}

void rg_ui_battle_record(rg_ui_battle_t *state, const rg_turn_result_t *result, bool battle_over) {
    if (result != NULL) {
        state->last_result = *result;
        state->has_result = true;
    }
    if (battle_over) {
        state->overlay_open = true;
    }
}
