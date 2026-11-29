#include "ui/rg_ui_battle.h"

#include <stdio.h>
#include <string.h>

#include "ui/rg_ui_text.h"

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
    int i;

    state->overlay_open = false;
    rg_ui_battle_no_result(state);
    /* Presentation state (ADR-0008): no screen entrance and no turn stamped
     * yet, gauges resting at empty so `rg_ui_battle_animate` fills them in
     * from zero when the screen becomes active. */
    state->enter_frame = RG_FX_NEVER;
    state->result_frame = RG_FX_NEVER;
    state->floats_spawned_frame = RG_FX_NEVER;
    state->shown_player_hp = 0;
    state->shown_enemy_hp = 0;
    state->shown_player_mp = 0;
    state->shown_enemy_mp = 0;
    state->hp_history_next = 0;
    state->chip_player_hp = 0;
    state->chip_enemy_hp = 0;
    for (i = 0; i < RG_UI_BATTLE_CHIP_LAG; i++) {
        state->hp_history_player[i] = 0;
        state->hp_history_enemy[i] = 0;
    }
    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        state->floats[i].active = false;
        state->floats[i].start = RG_FX_NEVER;
        state->floats[i].amount = 0;
        state->floats[i].on_enemy = false;
        state->floats[i].lane = 0;
    }
}

void rg_ui_battle_enter(rg_ui_battle_t *state, uint64_t frame) { state->enter_frame = frame; }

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

void rg_ui_battle_record(rg_ui_battle_t *state, const rg_turn_result_t *result, bool battle_over,
                         uint64_t frame) {
    if (result != NULL) {
        state->last_result = *result;
        state->has_result = true;
    }
    if (battle_over) {
        state->overlay_open = true;
    }
    if (frame != RG_FX_NEVER) {
        state->result_frame = frame;
    }
}

/* One step of the gauge easing: the gap closed per frame is proportional to the
 * gap itself, so every change settles in the same handful of frames whether it
 * was one point or a hundred. */
static rg_fx_t rg_ui_battle_ease(rg_fx_t shown, rg_fx_t target, int ticks) {
    rg_fx_t distance = target - shown;
    int step;

    if (distance == 0 || ticks <= 0) {
        return target;
    }
    step = (int)((distance < 0) ? -distance : distance);
    step = step / ticks + 1;
    return (rg_fx_t)rg_fx_approach((int)shown, (int)target, step);
}

/* Fills the float pool from a freshly stamped turn: one number per damage
 * event, staggered across three lanes so simultaneous hits stay readable. */
static void rg_ui_battle_seed_floats(rg_ui_battle_t *state) {
    const rg_turn_result_t *result = &state->last_result;
    int lane_by_target[2] = {0, 0};
    int i;

    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        state->floats[i].active = false;
    }
    for (i = 0; i < result->damage_event_count && i < RG_UI_BATTLE_FLOATS; i++) {
        const rg_damage_event_t *event = &result->damage_events[i];
        rg_ui_battle_float_t *fl = &state->floats[i];
        int side = (strcmp(event->target, "enemy") == 0) ? 1 : 0;

        fl->active = true;
        fl->start = state->result_frame;
        fl->amount = event->hp_damage;
        fl->on_enemy = (side == 1);
        fl->is_crit = event->is_crit;
        fl->is_fatigue = (strcmp(event->type, "fatigue") == 0);
        fl->lane = lane_by_target[side] % 3;
        lane_by_target[side]++;
    }
}

void rg_ui_battle_animate(rg_ui_battle_t *state, const rg_battle_t *battle, uint64_t frame) {
    int i;

    if (battle != NULL && battle->player != NULL && battle->enemy != NULL) {
        state->shown_player_hp = rg_ui_battle_ease(state->shown_player_hp, battle->player->stats.hp,
                                                   RG_UI_BATTLE_BAR_TICKS);
        state->shown_enemy_hp = rg_ui_battle_ease(state->shown_enemy_hp, battle->enemy->stats.hp,
                                                  RG_UI_BATTLE_BAR_TICKS);
        state->shown_player_mp = rg_ui_battle_ease(state->shown_player_mp, battle->player->stats.mp,
                                                   RG_UI_BATTLE_BAR_TICKS);
        state->shown_enemy_mp = rg_ui_battle_ease(state->shown_enemy_mp, battle->enemy->stats.mp,
                                                  RG_UI_BATTLE_BAR_TICKS);
        /*
         * The chip is the bar one beat ago, not a second easing: push the fresh
         * read-outs into the ring and read back the slot about to be
         * overwritten, which is exactly RG_UI_BATTLE_CHIP_LAG writes old. Once
         * the gauges stop moving the ring repeats itself and the two values
         * coincide, so the sliver of lost ground vanishes on the same frame the
         * bar settles rather than draining away asymptotically.
         */
        state->hp_history_player[state->hp_history_next] = state->shown_player_hp;
        state->hp_history_enemy[state->hp_history_next] = state->shown_enemy_hp;
        state->hp_history_next++;
        if (state->hp_history_next >= RG_UI_BATTLE_CHIP_LAG) {
            state->hp_history_next = 0;
        }
        state->chip_player_hp = state->hp_history_player[state->hp_history_next];
        state->chip_enemy_hp = state->hp_history_enemy[state->hp_history_next];
    }

    if (state->has_result && state->result_frame != state->floats_spawned_frame) {
        rg_ui_battle_seed_floats(state);
        state->floats_spawned_frame = state->result_frame;
    }
    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        if (state->floats[i].active &&
            !rg_fx_running(state->floats[i].start, frame, RG_UI_BATTLE_FLOAT_FRAMES)) {
            state->floats[i].active = false;
        }
    }
}

int rg_ui_battle_format_event(char *buf, int size, const rg_damage_event_t *event) {
    char amount[16];
    const char *who;

    if (size <= 0) {
        return 0;
    }
    if (event == NULL) {
        buf[0] = '\0';
        return 0;
    }

    /* `target` is the side that took the damage, so "enemy" reads as the player
     * landing a hit. */
    who = (strcmp(event->target, "enemy") == 0) ? "FOE" : "YOU";
    rg_ui_text_fx(amount, (int)sizeof(amount), event->hp_damage, 0);

    if (strcmp(event->type, "fatigue") == 0) {
        return snprintf(buf, (size_t)size, "%s -%s FTG", who, amount);
    }
    if (event->absorbed > 0) {
        char absorbed[16];

        rg_ui_text_fx(absorbed, (int)sizeof(absorbed), event->absorbed, 0);
        return snprintf(buf, (size_t)size, "%s -%s%s %s (+%s)", who, amount,
                        event->is_crit ? "!" : "", event->type, absorbed);
    }
    return snprintf(buf, (size_t)size, "%s -%s%s %s", who, amount, event->is_crit ? "!" : "",
                    event->type);
}
