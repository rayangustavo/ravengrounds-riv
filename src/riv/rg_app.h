#ifndef RG_APP_H
#define RG_APP_H

#include <stdint.h>

#include "core/rg_database.h"
#include "gameplay/rg_battle.h"
#include "gameplay/rg_game_run.h"
#include "ui/rg_ui.h"
#include "ui/rg_ui_battle.h"
#include "ui/rg_ui_class_draft.h"
#include "ui/rg_ui_menu.h"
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

    rg_game_run_t run;
    rg_battle_t battle;
    bool run_active;
    char race_id[RG_PLAYER_RACE_ID_MAX];
} rg_ui_app_t;

/* Starts on the title screen. `frame` seeds the menu's deterministic blink. */
void rg_ui_app_init(rg_ui_app_t *app, const rg_database_t *database, uint64_t frame);

/* Decodes the current frame's keyboard state into an abstract action. */
rg_ui_action_t rg_ui_app_decode_action(void);

/* Applies one action and advances the phase machine by a frame. */
void rg_ui_app_update(rg_ui_app_t *app, rg_ui_action_t action, uint64_t frame);

void rg_ui_app_draw(const rg_ui_app_t *app, uint64_t frame);

#endif /* RG_APP_H */
