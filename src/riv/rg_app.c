#include "riv/rg_app.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <riv.h>

#include "core/rg_outcard.h"
#include "ui/rg_ui_draw.h"

/* The build phase this cartridge reports in its output card (see ADR-0004). */
#define RG_UI_APP_BUILD_PHASE 5

static void rg_ui_app_enter_menu(rg_ui_app_t *app, uint64_t frame) {
    app->screen = RG_UI_SCREEN_MENU;
    rg_ui_menu_init(&app->menu, frame);
}

/* Rolls the armour reward and opens its draft modal, matching the original's
 * `generate_armor_reward` + `_open_armor_modal` pair. */
static void rg_ui_app_grant_armor_reward(rg_ui_app_t *app) {
    rg_game_run_generate_armor_reward(&app->run);
    rg_ui_shop_open_armor_modal(&app->shop_view);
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
        rg_ui_app_grant_armor_reward(app);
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
    case RG_UI_SHOP_COMMAND_BUY: {
        /* Buying a third matching copy merges inside `rg_skill_shop_buy`
         * (`buy_and_upgrade`), consuming the trio before the passive swap sweep
         * below could ever see it, so the armour reward has to proc here. The
         * original does exactly this on its own buy paths (shop.gd:1500,
         * shop.gd:1820), not only in `_check_skill_merge`. */
        bool merges = rg_skill_shop_can_upgrade_with_offer(shop, command->src_row);
        if (rg_skill_shop_buy(shop, command->src_row, command->dst_row) && merges) {
            rg_ui_app_grant_armor_reward(app);
        }
        break;
    }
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

    rg_game_run_start_novice(&app->run, app->database, app->seed, app->race_id);
    app->run_active = true;
    rg_ui_app_enter_shop(app);
}

void rg_ui_app_init(rg_ui_app_t *app, const rg_database_t *database, uint64_t frame,
                    uint64_t seed) {
    memset(app, 0, sizeof(*app));
    app->database = database;
    app->seed = seed;
    rg_ui_app_enter_menu(app, frame);
}

/*
 * The cartridge's key bindings. This table is the single source of truth for
 * two things that must never drift apart:
 *
 *   - `rg_ui_app_decode_action`: the action a press produces. First match wins,
 *     so the row order *is* the priority order.
 *   - `rg_ui_app_track_keys`: the key codes libriv is asked to deliver.
 *
 * The second half is not optional. libriv tracks only the gamepad codes by
 * default (`riv_init_input`), and with no gamepad attached the emulator
 * rewrites an untracked keyboard key to its gamepad alias before delivery
 * (rivemu/input.nelua) — so a key that is decoded but not tracked is never
 * pressed. The `RIV_GAMEPAD_*` rows are what those aliases decode as when a
 * real gamepad is connected.
 */
typedef struct {
    int key;
    rg_ui_action_t action;
} rg_key_binding_t;

static const rg_key_binding_t RG_KEY_BINDINGS[] = {
    /* Directions, with the keyboard aliases the original also accepts. */
    {RIV_KEYCODE_UP, RG_UI_ACTION_UP},
    {RIV_KEYCODE_W, RG_UI_ACTION_UP},
    {RIV_GAMEPAD_UP, RG_UI_ACTION_UP},
    {RIV_KEYCODE_DOWN, RG_UI_ACTION_DOWN},
    {RIV_KEYCODE_S, RG_UI_ACTION_DOWN},
    {RIV_GAMEPAD_DOWN, RG_UI_ACTION_DOWN},
    {RIV_KEYCODE_LEFT, RG_UI_ACTION_LEFT},
    {RIV_KEYCODE_A, RG_UI_ACTION_LEFT},
    {RIV_GAMEPAD_LEFT, RG_UI_ACTION_LEFT},
    {RIV_KEYCODE_RIGHT, RG_UI_ACTION_RIGHT},
    {RIV_KEYCODE_D, RG_UI_ACTION_RIGHT},
    {RIV_GAMEPAD_RIGHT, RG_UI_ACTION_RIGHT},
    /* Commit: start the battle, accept the round. */
    {RIV_KEYCODE_ENTER, RG_UI_ACTION_FIGHT},
    {RIV_KEYCODE_KP_ENTER, RG_UI_ACTION_FIGHT},
    {RIV_KEYCODE_SPACE, RG_UI_ACTION_FIGHT},
    {RIV_GAMEPAD_START, RG_UI_ACTION_FIGHT},
    /* Accept: buy, pick up, select. */
    {RIV_KEYCODE_Z, RG_UI_ACTION_CONFIRM},
    {RIV_GAMEPAD_A1, RG_UI_ACTION_CONFIRM},
    /* Back out. */
    {RIV_KEYCODE_ESCAPE, RG_UI_ACTION_CANCEL},
    {RIV_KEYCODE_BACKSPACE, RG_UI_ACTION_CANCEL},
    {RIV_GAMEPAD_A2, RG_UI_ACTION_CANCEL},
    /* Panel focus (race select) and the shop's page toggle. */
    {RIV_KEYCODE_TAB, RG_UI_ACTION_NEXT_PANEL},
    {RIV_KEYCODE_E, RG_UI_ACTION_NEXT_PANEL},
    {RIV_KEYCODE_Q, RG_UI_ACTION_PREV_PANEL},
    {RIV_GAMEPAD_L1, RG_UI_ACTION_PREV_PANEL},
    {RIV_GAMEPAD_R1, RG_UI_ACTION_NEXT_PANEL},
    /* Shop shortcuts. */
    {RIV_KEYCODE_X, RG_UI_ACTION_REFRESH},
    {RIV_KEYCODE_C, RG_UI_ACTION_SELL},
    {RIV_KEYCODE_DELETE, RG_UI_ACTION_SELL},
};

#define RG_KEY_BINDING_COUNT ((int)(sizeof(RG_KEY_BINDINGS) / sizeof(RG_KEY_BINDINGS[0])))

rg_ui_action_t rg_ui_app_decode_action(void) {
    int i;

    for (i = 0; i < RG_KEY_BINDING_COUNT; i++) {
        if (riv->keys[RG_KEY_BINDINGS[i].key].press) {
            return RG_KEY_BINDINGS[i].action;
        }
    }
    return RG_UI_ACTION_NONE;
}

void rg_ui_app_track_keys(void) {
    int i;

    for (i = 0; i < RG_KEY_BINDING_COUNT; i++) {
        riv->tracked_keys[RG_KEY_BINDINGS[i].key] = true;
    }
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

/* Textual storage for the id strings handed to the outcard builder. The card
 * only ever echoes ids, so a fixed budget keeps this off the heap. */
#define RG_UI_APP_ID_TEXT_MAX 16

typedef struct {
    rg_outcard_run_t run;
    rg_outcard_build_t build;
    char skill_text[RG_OUTCARD_BUILD_MAX][RG_UI_APP_ID_TEXT_MAX];
    char equipment_text[RG_OUTCARD_BUILD_MAX][RG_UI_APP_ID_TEXT_MAX];
} rg_ui_app_outcard_t;

static void rg_ui_app_id_text(char *text, size_t size, int id) {
    (void)snprintf(text, size, "%d", id);
}

/*
 * Armour is procedurally generated and has no stable id of its own, so the card
 * echoes the slot name and the variant index ("Weapon:3"). That pair is
 * deterministic and enough to reconstruct the piece from the generator.
 */
static void rg_ui_app_equipment_id_text(char *text, size_t size, const rg_armor_t *item) {
    (void)snprintf(text, size, "%s:%d", rg_armor_slot_name(item->slot), item->art_index);
}

static rg_outcard_result_t rg_ui_app_outcard_result(const rg_game_run_t *run) {
    if (rg_game_run_is_completed(run)) {
        return RG_OUTCARD_RESULT_VICTORY;
    }
    if (rg_game_run_is_over(run)) {
        return RG_OUTCARD_RESULT_DEFEAT;
    }
    return RG_OUTCARD_RESULT_ONGOING;
}

size_t rg_ui_app_format_outcard(const rg_ui_app_t *app, uint64_t frame, char *buf,
                                size_t buf_size) {
    rg_ui_app_outcard_t card;
    int i;

    memset(&card, 0, sizeof(card));
    if (app == NULL) {
        return rg_outcard_write(buf, buf_size, RG_UI_APP_BUILD_PHASE, frame, 0, NULL, NULL);
    }

    card.run.run_active = app->run_active;
    if (app->run_active) {
        const rg_game_run_t *run = &app->run;

        card.run.seed = app->seed;
        /* A Novice has no class yet; the card then reports a JSON null. */
        card.run.class_name =
            run->player.active_class_count > 0 ? run->player.character_class_name : NULL;
        card.run.race_id = run->player.race_id;
        card.run.final_round = run->current_round;
        card.run.result = rg_ui_app_outcard_result(run);

        for (i = 0; i < RG_PLAYER_BUILD_SLOTS && i < RG_OUTCARD_BUILD_MAX; i++) {
            const rg_skill_def_t *skill = run->player.build[i];

            if (skill != NULL) {
                rg_ui_app_id_text(card.skill_text[i], RG_UI_APP_ID_TEXT_MAX, skill->id);
                card.build.skill_ids[i] = card.skill_text[i];
                card.build.skill_count = i + 1;
            }
        }
        for (i = 0; i < RG_PLAYER_EQUIPMENT_SLOTS && i < RG_OUTCARD_BUILD_MAX; i++) {
            const rg_armor_opt_t *item = &run->player.equipment[i];

            if (item->present) {
                rg_ui_app_equipment_id_text(card.equipment_text[i], RG_UI_APP_ID_TEXT_MAX,
                                            &item->item);
                card.build.equipment_ids[i] = card.equipment_text[i];
                card.build.equipment_count = i + 1;
            }
        }
    }

    return rg_outcard_write(buf, buf_size, RG_UI_APP_BUILD_PHASE, frame, (int)app->screen,
                            &card.run, app->run_active ? &card.build : NULL);
}
