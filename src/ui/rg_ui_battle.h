#ifndef RG_UI_BATTLE_H
#define RG_UI_BATTLE_H

#include <stdbool.h>
#include <stdint.h>

#include "gameplay/rg_battle.h"
#include "gameplay/rg_fixed.h"
#include "ui/rg_ui.h"
#include "ui/rg_ui_fx.h"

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

/* Rising damage numbers over the niche that took the hit (ADR-0008). */
#define RG_UI_BATTLE_FLOATS 8
#define RG_UI_BATTLE_FLOAT_FRAMES 24

typedef struct {
    bool active;
    uint64_t start; /* frame the turn resolved */
    rg_fx_t amount; /* hp damage, fixed point, formatted at draw time */
    bool on_enemy;  /* whose niche the number rises from */
    bool is_crit;
    bool is_fatigue;
    int lane; /* 0..2, staggers simultaneous hits */
} rg_ui_battle_float_t;

/*
 * Frames the gauges take to catch up with a change of HP/MP. The step is
 * proportional to the gap, so a big hit and a small one settle in the same
 * number of frames: the bar drains visibly instead of teleporting.
 */
#define RG_UI_BATTLE_BAR_TICKS 8
/*
 * The "chip" is the sliver of recently lost HP left behind the bar, drawn in
 * the danger colour. It is not a second easing: a proportional easing has a
 * long tail, so two read-outs eased at different rates keep a hairline of red
 * between them for seconds after everything has stopped moving. It is the bar
 * as it looked this many frames ago, kept in a short ring, which makes the
 * sliver vanish exactly when the gauges settle.
 */
#define RG_UI_BATTLE_CHIP_LAG 8

typedef struct {
    bool overlay_open; /* the victory/defeat overlay is up */
    bool has_result;   /* `last_result` holds a resolved turn */
    rg_turn_result_t last_result;

    /*
     * Presentation state (ADR-0008): written on the update path by
     * `rg_ui_battle_enter` / `rg_ui_battle_record` / `rg_ui_battle_animate`,
     * and only read by the renderer. Never gameplay, never the output card.
     */
    uint64_t enter_frame;          /* frame the battle screen was entered */
    uint64_t result_frame;         /* frame the last turn resolved */
    uint64_t floats_spawned_frame; /* which result the floats already cover */
    rg_fx_t shown_player_hp;       /* eased read-outs: the bars drain, they */
    rg_fx_t shown_enemy_hp;        /* do not jump (RG_UI_BATTLE_BAR_TICKS */
    rg_fx_t shown_player_mp;       /* frames to converge whatever the gap). */
    rg_fx_t shown_enemy_mp;
    /* The gauges as they looked RG_UI_BATTLE_CHIP_LAG frames ago; the bar is
     * drawn over them, so the difference reads as a draining red sliver. */
    rg_fx_t hp_history_player[RG_UI_BATTLE_CHIP_LAG];
    rg_fx_t hp_history_enemy[RG_UI_BATTLE_CHIP_LAG];
    int hp_history_next;    /* next ring slot to write */
    rg_fx_t chip_player_hp; /* what the ring says the bar used to be */
    rg_fx_t chip_enemy_hp;
    rg_ui_battle_float_t floats[RG_UI_BATTLE_FLOATS];
} rg_ui_battle_t;

void rg_ui_battle_init(rg_ui_battle_t *state);

/* Marks the frame the battle screen became active, so the portraits can slide
 * in and the gauges fill from empty to their real value. */
void rg_ui_battle_enter(rg_ui_battle_t *state, uint64_t frame);

/* Maps a confirm/fight press to a command. `battle_over` opens the overlay the
 * first time the battle is found finished. */
rg_ui_battle_command_t rg_ui_battle_handle(rg_ui_battle_t *state, rg_ui_action_t action,
                                           bool battle_over);

/* Stores a resolved turn for display and opens the overlay when it ended the
 * battle. When `frame` is not RG_FX_NEVER it also stamps the turn so the
 * renderer can raise floats and flash the niches that were hit. */
void rg_ui_battle_record(rg_ui_battle_t *state, const rg_turn_result_t *result, bool battle_over,
                         uint64_t frame);

/*
 * Advances the presentation-only animation by one frame: it eases the gauges
 * towards the real stats, seeds the floats for a freshly stamped turn, and
 * retires expired ones. Called every update frame from `src/riv` (ADR-0008);
 * a NULL `battle` leaves the gauges where they are.
 */
void rg_ui_battle_animate(rg_ui_battle_t *state, const rg_battle_t *battle, uint64_t frame);

/* Formats one damage event for the combat read-out, e.g. "FOE -12 physical" or
 * "YOU -7 magic (+3)" (the parenthesised part is absorbed damage). snprintf-like:
 * writes a NUL-terminated string when `size > 0` and returns the full length. */
int rg_ui_battle_format_event(char *buf, int size, const rg_damage_event_t *event);

#endif /* RG_UI_BATTLE_H */
