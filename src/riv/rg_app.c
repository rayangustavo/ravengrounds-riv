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

/* Runs the shop's automatic 3-into-1 merge. A merge immediately rolls the
 * armour reward and opens its modal, matching the original's `_check_skill_merge`
 * plus `_open_armor_modal` pair. */
static void rg_ui_app_shop_check_merge(rg_ui_app_t *app) {
    rg_skill_merge_result_t merge;

    if (app->shop_view.armor_modal) {
        return;
    }
    merge = rg_skill_shop_check_and_execute_merge(&app->run.shop);
    if (merge.merged) {
        rg_game_run_generate_armor_reward(&app->run);
        rg_ui_shop_open_armor_modal(&app->shop_view);
    }
}

static void rg_ui_app_enter_shop(rg_ui_app_t *app) {
    app->screen = RG_UI_SCREEN_SHOP;
    rg_ui_shop_init(&app->shop_view);
    rg_ui_app_shop_check_merge(app);
}

static void rg_ui_app_enter_battle(rg_ui_app_t *app) {
    rg_game_run_prepare_battle(&app->run, &app->battle);
    rg_ui_battle_init(&app->battle_view);
    app->screen = RG_UI_SCREEN_BATTLE;
}

static void rg_ui_app_enter_class_draft(rg_ui_app_t *app) {
    int ids[RG_UI_CLASS_DRAFT_MAX];
    int count;

    rg_ui_class_draft_init(&app->class_draft);
    count = rg_game_run_roll_class_draft_choices(&app->run, ids, RG_UI_CLASS_DRAFT_MAX);
    rg_ui_class_draft_set_choices(&app->class_draft, ids, count);
    app->screen = RG_UI_SCREEN_CLASS_DRAFT;
}

static void rg_ui_app_leave_battle(rg_ui_app_t *app) {
    if (rg_battle_is_over(&app->battle)) {
        if (app->battle.outcome == RG_BATTLE_PLAYER_WON) {
            rg_game_run_on_battle_won(&app->run);
        } else {
            rg_game_run_on_battle_lost(&app->run);
        }
    }
    if (rg_game_run_is_over(&app->run) || rg_game_run_is_completed(&app->run)) {
        app->screen = RG_UI_SCREEN_GAME_OVER;
        return;
    }
    if (rg_game_run_should_draft_class(&app->run)) {
        rg_ui_app_enter_class_draft(app);
        return;
    }
    rg_ui_app_enter_shop(app);
}

/* Applies a shop command to the gameplay layer. The kernel is pure, so every
 * mutation the shop screen implies is funnelled through here. */
static void rg_ui_app_apply_shop_command(rg_ui_app_t *app, const rg_ui_shop_command_t *command) {
    rg_skill_shop_t *shop = &app->run.shop;

    switch (command->kind) {
    case RG_UI_SHOP_COMMAND_BUY:
        (void)rg_skill_shop_buy(shop, command->src_row, command->dst_row);
        break;
    case RG_UI_SHOP_COMMAND_SELL:
        (void)rg_skill_shop_sell(shop, command->src_row);
        break;
    case RG_UI_SHOP_COMMAND_SWAP_OFFERS:
        rg_skill_shop_swap_offers(shop, command->src_row, command->dst_row);
        break;
    case RG_UI_SHOP_COMMAND_SWAP_BUILD:
        rg_skill_shop_swap_build_slots(shop, command->src_row, command->dst_row);
        break;
    case RG_UI_SHOP_COMMAND_REFRESH:
        (void)rg_skill_shop_refresh(shop, &app->run.rng);
        break;
    case RG_UI_SHOP_COMMAND_CONFIRM_ARMOR:
        (void)rg_game_run_confirm_armor_reward(&app->run, command->src_row);
        rg_ui_shop_close_armor_modal(&app->shop_view);
        rg_ui_app_shop_check_merge(app);
        break;
    case RG_UI_SHOP_COMMAND_FIGHT:
        rg_ui_app_enter_battle(app);
        break;
    case RG_UI_SHOP_COMMAND_NONE:
    default:
        break;
    }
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
    rg_ui_app_enter_shop(app);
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
    if (riv->keys[RIV_KEYCODE_ENTER].press || riv->keys[RIV_KEYCODE_KP_ENTER].press ||
        riv->keys[RIV_KEYCODE_SPACE].press) {
        return RG_UI_ACTION_FIGHT;
    }
    if (riv->keys[RIV_KEYCODE_Z].press) {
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
    if (riv->keys[RIV_KEYCODE_X].press) {
        return RG_UI_ACTION_REFRESH;
    }
    if (riv->keys[RIV_KEYCODE_C].press || riv->keys[RIV_KEYCODE_DELETE].press) {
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
    case RG_UI_SCREEN_SHOP: {
        rg_ui_shop_command_t command =
            rg_ui_shop_handle(&app->shop_view, action, &app->run.shop, &app->run.player);

        rg_ui_app_apply_shop_command(app, &command);
        if (command.kind != RG_UI_SHOP_COMMAND_FIGHT &&
            command.kind != RG_UI_SHOP_COMMAND_CONFIRM_ARMOR) {
            rg_ui_app_shop_check_merge(app);
        }
        break;
    }
    case RG_UI_SCREEN_BATTLE: {
        bool over = rg_battle_is_over(&app->battle);
        rg_ui_battle_command_t command = rg_ui_battle_handle(&app->battle_view, action, over);

        if (command.kind == RG_UI_BATTLE_COMMAND_EXECUTE_TURN) {
            rg_turn_result_t result;
            int i;

            rg_battle_execute_turn(&app->battle, &result);
            for (i = 0; i < result.skill_cast_count; i++) {
                rg_game_run_record_skill_cast(&app->run, result.skill_casts[i]);
            }
            rg_ui_battle_record(&app->battle_view, &result, rg_battle_is_over(&app->battle));
        } else if (command.kind == RG_UI_BATTLE_COMMAND_CONTINUE) {
            rg_ui_app_leave_battle(app);
        }
        break;
    }
    case RG_UI_SCREEN_CLASS_DRAFT: {
        rg_ui_class_draft_result_t result = rg_ui_class_draft_handle(&app->class_draft, action);

        if (result == RG_UI_CLASS_DRAFT_PICK) {
            rg_game_run_select_drafted_class(&app->run,
                                             rg_ui_class_draft_selected_id(&app->class_draft));
            rg_ui_app_enter_shop(app);
        }
        break;
    }
    case RG_UI_SCREEN_GAME_OVER:
        if (action == RG_UI_ACTION_CONFIRM || action == RG_UI_ACTION_FIGHT) {
            rg_ui_app_enter_menu(app, frame);
        }
        break;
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
        rg_ui_draw_shop(&app->shop_view, &app->run);
        break;
    case RG_UI_SCREEN_CLASS_DRAFT:
        rg_ui_draw_class_draft(&app->class_draft, &app->run);
        break;
    case RG_UI_SCREEN_BATTLE:
        rg_ui_draw_battle(&app->battle_view, &app->run, &app->battle);
        break;
    case RG_UI_SCREEN_GAME_OVER:
        rg_ui_draw_game_over(&app->run);
        break;
    default:
        break;
    }
}
