#ifndef RG_APP_H
#define RG_APP_H

#include <stddef.h>
#include <stdint.h>

#include "core/rg_database.h"
#include "gameplay/rg_battle.h"
#include "gameplay/rg_game_run.h"
#include "riv/rg_music.h"
#include "ui/rg_ui.h"
#include "ui/rg_ui_battle.h"
#include "ui/rg_ui_class_draft.h"
#include "ui/rg_ui_menu.h"
#include "ui/rg_ui_options.h"
#include "ui/rg_ui_race_select.h"
#include "ui/rg_ui_shop.h"

/*
 * The application controller: it owns the database, the run and the per-screen
 * presentation state, and drives the phase machine the original `GameState`
 * describes (menu -> race select -> shop -> battle -> class draft). It decodes
 * RIV input, feeds abstract actions to the presentation kernel, applies the
 * returned intents to `src/gameplay`, and calls the renderer.
 *
 * Lives in the platform layer because it needs libriv for input; the pure
 * kernel it drives stays testable (see ADR-0007).
 */

typedef struct {
    const rg_database_t *database;
    rg_ui_screen_t screen;

    rg_ui_menu_t menu;
    rg_ui_race_select_t race_select;
    rg_ui_shop_t shop_view;
    rg_ui_battle_t battle_view;
    rg_ui_class_draft_t class_draft;
    rg_ui_options_t options;

    rg_game_run_t run;
    rg_battle_t battle;
    bool run_active;
    char race_id[RG_PLAYER_RACE_ID_MAX];

    /*
     * Presentation clocks (ADR-0008). `frame` is stamped at the top of every
     * update and is the only clock the screens see; `prev_screen`/`screen_frame`
     * drive the transition curtain; `input_lock_until` swallows input right
     * after a screen change so a held key cannot chain two transitions. None of
     * these are read by `src/gameplay` nor written to the output card.
     */
    uint64_t frame;
    rg_ui_screen_t prev_screen;
    uint64_t screen_frame;
    uint64_t input_lock_until;

    /* Deterministic music state */
    rg_music_state_t music;
    rg_ui_screen_t options_prev_screen;
    rg_audio_vol_t audio_vol;
    int last_player_hp;
    int last_enemy_hp;
    bool low_hp_warned;
    uint64_t last_nav_frame;
    int nav_step;

    /* External run seed, read from the RIV input card at startup. It is the
     * only part of a run that cannot be re-derived from the replay itself, so
     * it must be an explicit input (see ADR-0004 and `rg_run_seed`). */
    uint64_t seed;
} rg_ui_app_t;

/* Starts on the title screen. `frame` seeds the menu's deterministic blink;
 * `seed` becomes the run seed once a run starts. */
void rg_ui_app_init(rg_ui_app_t *app, const rg_database_t *database, uint64_t frame, uint64_t seed);

/*
 * Declares the key codes the cartridge reads, so libriv delivers them. libriv
 * tracks only the gamepad codes by default; a keyboard key that is not declared
 * here is rewritten to its gamepad alias and its own `press` state stays false,
 * which silently disables the key. Call once before the frame loop. The set is
 * derived from the same bindings `rg_ui_app_decode_action` reads.
 */
void rg_ui_app_track_keys(void);

/* Decodes the current frame's keyboard state into an abstract action. */
rg_ui_action_t rg_ui_app_decode_action(void);

/*
 * True while SHIFT is held: a *view* modifier, never an action. It swaps the
 * shop's skill tooltip for its full scaling formula (the original's
 * InspectWindow toggle). The keys are tracked so libriv delivers them, but
 * they produce no command, so they cannot change a run — the replay records
 * the same key and re-simulates to the same output card.
 */
bool rg_ui_app_details_held(void);

/* Applies one action and advances the phase machine by a frame. */
void rg_ui_app_update(rg_ui_app_t *app, rg_ui_action_t action, uint64_t frame);

void rg_ui_app_draw(const rg_ui_app_t *app, uint64_t frame);

/*
 * Formats the ADR-0004 output card describing `app`'s current state into `buf`
 * (NUL-terminated, `buf_size` bytes), returning the bytes written. The platform
 * layer hands the result to `riv->outcard`.
 */
size_t rg_ui_app_format_outcard(const rg_ui_app_t *app, uint64_t frame, char *buf, size_t buf_size);

#endif /* RG_APP_H */
