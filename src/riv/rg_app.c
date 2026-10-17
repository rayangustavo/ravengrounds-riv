#include "riv/rg_app.h"

#include <stddef.h>
#include <string.h>

#include <riv.h>

#include "ui/rg_ui_draw.h"

/*
 * Phase 4 placeholder seed. Phase 5 derives the run seed from the input card so
 * a replay is reproducible; until then a fixed constant keeps runs deterministic
 * within a session.
 */
#define RG_UI_APP_SEED UINT64_C(0x524156454E465245)

static void rg_ui_app_enter_menu(rg_ui_app_t *app, uint64_t frame) {
    app->screen = RG_UI_SCREEN_MENU;
    rg_ui_menu_init(&app->menu, frame);
}

static void rg_ui_app_start_run(rg_ui_app_t *app, const char *race_id) {
    size_t len = strlen(race_id);

    if (len >= sizeof(app->race_id)) {
        len = sizeof(app->race_id) - 1;
    }
    memcpy(app->race_id, race_id, len);
    app->race_id[len] = '\0';

    rg_game_run_start_novice(&app->run, app->database, RG_UI_APP_SEED, app->race_id);
    app->run_active = true;
    app->screen = RG_UI_SCREEN_SHOP;
}

void rg_ui_app_init(rg_ui_app_t *app, const rg_database_t *database, uint64_t frame) {
    memset(app, 0, sizeof(*app));
    app->database = database;
    rg_ui_app_enter_menu(app, frame);
}

rg_ui_action_t rg_ui_app_decode_action(void) {
    if (riv->keys[RIV_KEYCODE_UP].press || riv->keys[RIV_KEYCODE_W].press) {
        return RG_UI_ACTION_UP;
    }
    if (riv->keys[RIV_KEYCODE_DOWN].press || riv->keys[RIV_KEYCODE_S].press) {
        return RG_UI_ACTION_DOWN;
    }
    if (riv->keys[RIV_KEYCODE_LEFT].press || riv->keys[RIV_KEYCODE_A].press) {
        return RG_UI_ACTION_LEFT;
    }
    if (riv->keys[RIV_KEYCODE_RIGHT].press || riv->keys[RIV_KEYCODE_D].press) {
        return RG_UI_ACTION_RIGHT;
    }
    if (riv->keys[RIV_KEYCODE_ENTER].press || riv->keys[RIV_KEYCODE_SPACE].press ||
        riv->keys[RIV_KEYCODE_Z].press) {
        return RG_UI_ACTION_CONFIRM;
    }
    if (riv->keys[RIV_KEYCODE_ESCAPE].press || riv->keys[RIV_KEYCODE_BACKSPACE].press) {
        return RG_UI_ACTION_CANCEL;
    }
    if (riv->keys[RIV_KEYCODE_TAB].press || riv->keys[RIV_KEYCODE_E].press) {
        return RG_UI_ACTION_NEXT_PANEL;
    }
    if (riv->keys[RIV_KEYCODE_Q].press) {
        return RG_UI_ACTION_PREV_PANEL;
    }
    if (riv->keys[RIV_KEYCODE_X].press || riv->keys[RIV_KEYCODE_DELETE].press) {
        return RG_UI_ACTION_SELL;
    }
    return RG_UI_ACTION_NONE;
}

/* The title screen starts on *any* key, as the original does. */
static bool rg_ui_any_key_pressed(void) {
    int i;

    for (i = 0; i < RIV_NUM_KEYCODE; i++) {
        if (riv->keys[i].press) {
            return true;
        }
    }
    return false;
}

void rg_ui_app_update(rg_ui_app_t *app, rg_ui_action_t action, uint64_t frame) {
    switch (app->screen) {
    case RG_UI_SCREEN_MENU:
        if (rg_ui_menu_handle(&app->menu, action) || rg_ui_any_key_pressed()) {
            app->screen = RG_UI_SCREEN_RACE_SELECT;
            rg_ui_race_select_init(&app->race_select, "human");
        }
        break;
    case RG_UI_SCREEN_RACE_SELECT: {
        rg_ui_race_select_result_t result = rg_ui_race_select_handle(&app->race_select, action);

        if (result == RG_UI_RACE_SELECT_CONFIRM) {
            const rg_race_def_t *race = rg_ui_race_select_current(&app->race_select);
            rg_ui_app_start_run(app, race ? race->id : "human");
        } else if (result == RG_UI_RACE_SELECT_BACK) {
            rg_ui_app_enter_menu(app, frame);
        }
        break;
    }
    default:
        break;
    }
}

void rg_ui_app_draw(const rg_ui_app_t *app, uint64_t frame) {
    switch (app->screen) {
    case RG_UI_SCREEN_MENU:
        rg_ui_draw_menu(&app->menu, frame);
        break;
    case RG_UI_SCREEN_RACE_SELECT:
        rg_ui_draw_race_select(&app->race_select);
        break;
    case RG_UI_SCREEN_SHOP:
        rg_ui_draw_placeholder("SHOP");
        break;
    case RG_UI_SCREEN_CLASS_DRAFT:
        rg_ui_draw_placeholder("CLASS DRAFT");
        break;
    case RG_UI_SCREEN_BATTLE:
        rg_ui_draw_placeholder("BATTLE");
        break;
    case RG_UI_SCREEN_GAME_OVER:
        rg_ui_draw_placeholder("GAME OVER");
        break;
    default:
        break;
    }
}
