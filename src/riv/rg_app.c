#include "riv/rg_app.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <riv.h>

#include "core/rg_outcard.h"
#include "riv/rg_audio.h"
#include "riv/rg_music.h"
#include "ui/rg_ui_draw.h"

/* The build phase this cartridge reports in its output card (see ADR-0004). */
#define RG_UI_APP_BUILD_PHASE 5

static void rg_ui_app_set_screen(rg_ui_app_t *app, rg_ui_screen_t screen) {
    if (app->screen != screen) {
        app->prev_screen = app->screen;
    }
    app->screen = screen;
    /* A screen change restarts both the transition curtain and the input lock,
     * so a held key cannot chain two transitions in a row. */
    app->screen_frame = app->frame;
    app->input_lock_until = app->frame + RG_UI_TRANSITION_FRAMES;
}

static void rg_ui_app_enter_menu(rg_ui_app_t *app, uint64_t frame) {
    app->frame = frame;
    rg_ui_app_set_screen(app, RG_UI_SCREEN_MENU);
    rg_ui_menu_init(&app->menu, frame);
    rg_music_set(&app->music, RG_MUS_MENU, frame);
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
    rg_ui_app_set_screen(app, RG_UI_SCREEN_SHOP);
    rg_ui_shop_init(&app->shop_view);
    rg_ui_shop_animate(&app->shop_view, &app->run.shop, app->frame);
    rg_ui_app_shop_check_merge(app);
    rg_music_set(&app->music, RG_MUS_SHOP, app->frame);
}

static void rg_ui_app_enter_battle(rg_ui_app_t *app) {
    rg_game_run_prepare_battle(&app->run, &app->battle);
    rg_ui_battle_init(&app->battle_view);
    rg_ui_battle_enter(&app->battle_view, app->frame);
    rg_ui_app_set_screen(app, RG_UI_SCREEN_BATTLE);
    rg_audio_play(RG_SFX_BATTLE_START);
    rg_music_set(&app->music, RG_MUS_BATTLE, app->frame);
    app->last_player_hp = app->battle.player ? app->battle.player->stats.hp : 0;
    app->last_enemy_hp = app->battle.enemy ? app->battle.enemy->stats.hp : 0;
    app->low_hp_warned = 0;
}

static void rg_ui_app_enter_class_draft(rg_ui_app_t *app) {
    int ids[RG_UI_CLASS_DRAFT_MAX];
    int count;

    rg_ui_class_draft_init(&app->class_draft);
    count = rg_game_run_roll_class_draft_choices(&app->run, ids, RG_UI_CLASS_DRAFT_MAX);
    rg_ui_class_draft_set_choices(&app->class_draft, ids, count);
    rg_ui_class_draft_enter(&app->class_draft, app->frame);
    rg_ui_app_set_screen(app, RG_UI_SCREEN_CLASS_DRAFT);
    rg_music_set(&app->music, RG_MUS_DRAFT, app->frame);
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
        rg_audio_play(RG_SFX_DEFEAT);
        rg_audio_play(RG_SFX_GAMEOVER_ENTER);
        rg_ui_app_set_screen(app, RG_UI_SCREEN_GAME_OVER);
        rg_music_set(&app->music, RG_MUS_GAMEOVER, app->frame);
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
    case RG_UI_SHOP_COMMAND_TOGGLE_FREEZE:
        (void)rg_skill_shop_toggle_freeze(shop, command->src_row);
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
    app->frame = frame;
    rg_music_init(&app->music);
    app->audio_vol.master = 0.90f;
    app->audio_vol.music = 0.70f;
    app->audio_vol.sfx = 0.95f;
    app->audio_vol.muted = false;
    rg_audio_set_vol(&app->audio_vol);
    /* Boot straight into the menu: `enter_menu` runs through `set_screen`, so
     * the first frame already carries a `screen_frame` for the curtain to open
     * from and arms the input lock like any later screen change does. */
    app->prev_screen = RG_UI_SCREEN_MENU;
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
    {RIV_KEYCODE_F, RG_UI_ACTION_FREEZE},
    {RIV_GAMEPAD_A4, RG_UI_ACTION_FREEZE},
};

#define RG_KEY_BINDING_COUNT ((int)(sizeof(RG_KEY_BINDINGS) / sizeof(RG_KEY_BINDINGS[0])))

/*
 * Key repeat policy (INV-4, ADR-0008). Only the four directions repeat while
 * held, which is what makes long lists (shop, races, draft) pleasant to walk.
 * Everything else — CONFIRM, FIGHT, SELL, REFRESH, CANCEL, panel switches —
 * stays edge-triggered, so a key held across a screen change can never chain
 * a purchase or resolve several turns.
 *
 * `riv_is_key_repeat_press` is a pure function of `riv.frame` and the key's
 * `down_frame`, so a held key repeats on exactly the same frames in a replay.
 * It is *not* the same as the old edge-only log, so an old `.rivlog` replayed
 * against this build walks lists differently; see ADR-0008.
 */
#define RG_UI_REPEAT_DELAY 20 /* frames before a held direction starts repeating */
#define RG_UI_REPEAT_RATE 20  /* repeats/second => one step every 3 frames */

static bool rg_ui_binding_fires(const rg_key_binding_t *binding) {
    switch (binding->action) {
    case RG_UI_ACTION_UP:
    case RG_UI_ACTION_DOWN:
    case RG_UI_ACTION_LEFT:
    case RG_UI_ACTION_RIGHT:
        return riv_is_key_repeat_press((uint8_t)binding->key, RG_UI_REPEAT_DELAY,
                                       RG_UI_REPEAT_RATE);
    default:
        return riv->keys[binding->key].press;
    }
}

rg_ui_action_t rg_ui_app_decode_action(void) {
    int i;

    for (i = 0; i < RG_KEY_BINDING_COUNT; i++) {
        if (rg_ui_binding_fires(&RG_KEY_BINDINGS[i])) {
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
    /* SHIFT is a view modifier rather than an action (`rg_ui_app_details_held`),
     * so it lives outside the bindings table but still needs declaring. */
    riv->tracked_keys[RIV_KEYCODE_LEFT_SHIFT] = true;
    riv->tracked_keys[RIV_KEYCODE_RIGHT_SHIFT] = true;
}

bool rg_ui_app_details_held(void) {
    return riv->keys[RIV_KEYCODE_LEFT_SHIFT].down || riv->keys[RIV_KEYCODE_RIGHT_SHIFT].down;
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
    bool locked;

    app->frame = frame;
    /*
     * Right after a screen change the transition curtain is still up, so input
     * is swallowed: this is what stops a held ENTER on the game-over screen
     * from bouncing straight back into a new run on the same key. Presentation
     * still animates, only the action is dropped (ADR-0008).
     */
    locked = frame < app->input_lock_until;
    if (locked) {
        action = RG_UI_ACTION_NONE;
    }

    /* Global ESC to open/close Options */
    if (riv != NULL && riv->keys[RIV_KEYCODE_ESCAPE].press) {
        if (app->screen == RG_UI_SCREEN_OPTIONS) {
            rg_ui_app_set_screen(app, app->options_prev_screen);
            rg_audio_set_vol(&app->audio_vol);
            return;
        }
        if (app->screen == RG_UI_SCREEN_SHOP && app->shop_view.armor_modal) {
            /* let shop handle cancel */
        } else if (!locked) {
            app->options_prev_screen = app->screen;
            rg_ui_options_init(&app->options, frame);
            app->options.vol = app->audio_vol;
            rg_ui_options_init(&app->options, frame);
            app->options.vol = app->audio_vol;
            rg_ui_app_set_screen(app, RG_UI_SCREEN_OPTIONS);
            rg_audio_set_vol(&app->audio_vol);
            return;
        }
    }

    switch (app->screen) {
    case RG_UI_SCREEN_MENU:
        if (!locked && (rg_ui_menu_handle(&app->menu, action) || rg_ui_any_key_pressed())) {
            rg_audio_play(RG_SFX_START);
            rg_ui_app_set_screen(app, RG_UI_SCREEN_RACE_SELECT);
            rg_ui_race_select_init(&app->race_select, "human");
        }
        break;
    case RG_UI_SCREEN_RACE_SELECT: {
        int previous_index = app->race_select.selected_index;
        bool previous_open = app->race_select.modal_open;
        rg_ui_race_select_result_t result = rg_ui_race_select_handle(&app->race_select, action);

        rg_ui_race_select_note_action(&app->race_select, previous_index, previous_open, frame);
        if (result == RG_UI_RACE_SELECT_CONFIRM) {
            const rg_race_def_t *race = rg_ui_race_select_current(&app->race_select);
            rg_audio_play(RG_SFX_CONFIRM);
            rg_ui_app_start_run(app, race ? race->id : "human");
        } else if (result == RG_UI_RACE_SELECT_BACK) {
            rg_audio_play(RG_SFX_CANCEL);
            rg_ui_app_enter_menu(app, frame);
        }
        break;
    }
    case RG_UI_SCREEN_SHOP: {
        rg_ui_shop_cursor_t before = rg_ui_shop_cursor(&app->shop_view);
        rg_ui_shop_command_t command;

        /* Stamped on the update path like every other presentation flag. */
        bool det_before = app->shop_view.details;
        app->shop_view.details = rg_ui_app_details_held();
        if (app->shop_view.details != det_before) {
            rg_audio_play(RG_SFX_INSPECT_TOGGLE);
        }
        command = rg_ui_shop_handle(&app->shop_view, action, &app->run.shop, &app->run.player);

        rg_ui_shop_cursor_t after_cur = rg_ui_shop_cursor(&app->shop_view);
        if (before.row != after_cur.row || before.column != after_cur.column ||
            before.page != after_cur.page || before.gear_row != after_cur.gear_row) {
            if (frame >= app->last_nav_frame + 3) { /* throttle nav repeat a bit */
                rg_audio_play(RG_SFX_NAV);
                app->last_nav_frame = frame;
                app->nav_step++;
            }
        }
        rg_ui_shop_note_move(&app->shop_view, before, frame);
        rg_ui_shop_note_action(&app->shop_view, command, frame);
        rg_ui_shop_animate(&app->shop_view, &app->run.shop, frame);
        /* Play SFX before applying side effects that might change screen. */
        switch (command.kind) {
        case RG_UI_SHOP_COMMAND_BUY: {
            bool merges = rg_skill_shop_can_upgrade_with_offer(&app->run.shop, command.src_row);
            rg_audio_play(RG_SFX_BUY);
            if (merges)
                rg_audio_play(RG_SFX_MERGE);
            break;
        }
        case RG_UI_SHOP_COMMAND_SELL:
            rg_audio_play(RG_SFX_SELL);
            break;
        case RG_UI_SHOP_COMMAND_REFRESH:
            rg_audio_play(RG_SFX_REFRESH);
            break;
        case RG_UI_SHOP_COMMAND_TOGGLE_FREEZE:
            rg_audio_play(RG_SFX_INSPECT_TOGGLE);
            break;
        case RG_UI_SHOP_COMMAND_CONFIRM_ARMOR:
            rg_audio_play(RG_SFX_ARMOR_EQUIP);
            break;
        case RG_UI_SHOP_COMMAND_FIGHT:
            rg_audio_play(RG_SFX_FIGHT);
            break;
        case RG_UI_SHOP_COMMAND_SWAP_OFFERS:
        case RG_UI_SHOP_COMMAND_SWAP_BUILD:
            rg_audio_play(RG_SFX_SWAP);
            break;
        default:
            break;
        }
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

            rg_audio_play(RG_SFX_TURN_EXEC);
            rg_battle_execute_turn(&app->battle, &result);
            for (i = 0; i < result.skill_cast_count; i++) {
                rg_game_run_record_skill_cast(&app->run, result.skill_casts[i]);
            }
            /* simple battle SFX from result */
            if (result.damage_event_count > 0) {
                int ev;
                int had_hit = 0, had_crit = 0, had_block = 0;
                for (ev = 0; ev < result.damage_event_count; ev++) {
                    if (result.damage_events[ev].hp_damage > 0) {
                        had_hit = 1;
                        if (result.damage_events[ev].hp_damage > RG_FX_ONE * 2)
                            had_crit = 1;
                    }
                    if (result.damage_events[ev].absorbed > 0)
                        had_block = 1;
                }
                if (had_crit)
                    rg_audio_play(RG_SFX_HIT_CRIT);
                else if (had_hit)
                    rg_audio_play(RG_SFX_HIT);
                else
                    rg_audio_play(RG_SFX_MISS);
                if (had_block)
                    rg_audio_play(RG_SFX_BLOCK);
            } else {
                rg_audio_play(RG_SFX_MISS);
            }
            if (result.outcome == RG_BATTLE_PLAYER_WON || result.outcome == RG_BATTLE_ENEMY_WON) {
                /* death cue */
                rg_audio_play(RG_SFX_UNIT_DEATH);
            }
            rg_ui_battle_record(&app->battle_view, &result, rg_battle_is_over(&app->battle), frame);
        } else if (command.kind == RG_UI_BATTLE_COMMAND_CONTINUE) {
            if (app->battle.outcome == RG_BATTLE_PLAYER_WON) {
                rg_audio_play(RG_SFX_VICTORY);
                rg_music_set(&app->music, RG_MUS_VICTORY_ST, frame);
            } else if (app->battle.outcome == RG_BATTLE_ENEMY_WON) {
                rg_audio_play(RG_SFX_DEFEAT);
                rg_music_set(&app->music, RG_MUS_DEFEAT_ST, frame);
            } else {
                rg_audio_play(RG_SFX_CONFIRM);
            }
            rg_ui_app_leave_battle(app);
        }
        /* low HP warning edge */
        if (app->battle.player) {
            int php = app->battle.player->stats.hp;
            if (!app->low_hp_warned && php <= 25) {
                rg_audio_play(RG_SFX_LOW_HP);
                app->low_hp_warned = 1;
            }
            app->last_player_hp = php;
        }
        rg_ui_battle_animate(&app->battle_view, &app->battle, frame);
        break;
    }
    case RG_UI_SCREEN_CLASS_DRAFT: {
        int previous_selected = app->class_draft.selected;
        rg_ui_class_draft_result_t result = rg_ui_class_draft_handle(&app->class_draft, action);

        if (app->class_draft.selected != previous_selected) {
            rg_audio_play(RG_SFX_NAV);
        }
        rg_ui_class_draft_note_action(&app->class_draft, previous_selected, result, frame);
        if (result == RG_UI_CLASS_DRAFT_PICK) {
            rg_audio_play(RG_SFX_CONFIRM);
            rg_game_run_select_drafted_class(&app->run,
                                             rg_ui_class_draft_selected_id(&app->class_draft));
            rg_ui_app_enter_shop(app);
        }
        break;
    }
    case RG_UI_SCREEN_GAME_OVER:
        if (!locked && (action == RG_UI_ACTION_CONFIRM || action == RG_UI_ACTION_FIGHT)) {
            rg_audio_play(RG_SFX_START);
            rg_ui_app_enter_menu(app, frame);
        }
        break;
    case RG_UI_SCREEN_OPTIONS: {
        rg_ui_action_t ores = rg_ui_options_handle(&app->options, action, frame);
        app->audio_vol = app->options.vol;
        rg_audio_set_vol(&app->audio_vol);
        if (ores == RG_UI_ACTION_CANCEL) {
            rg_ui_app_set_screen(app, app->options_prev_screen);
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
        rg_ui_draw_race_select(&app->race_select, frame);
        break;
    case RG_UI_SCREEN_SHOP:
        rg_ui_draw_shop(&app->shop_view, &app->run, frame);
        break;
    case RG_UI_SCREEN_CLASS_DRAFT:
        rg_ui_draw_class_draft(&app->class_draft, &app->run, frame);
        break;
    case RG_UI_SCREEN_BATTLE:
        rg_ui_draw_battle(&app->battle_view, &app->run, &app->battle, frame);
        break;
    case RG_UI_SCREEN_GAME_OVER:
        rg_ui_draw_game_over(&app->run, frame);
        break;
    case RG_UI_SCREEN_OPTIONS:
        rg_ui_draw_options(&app->options, frame);
        break;
    default:
        break;
    }

    /* The curtain is the last thing drawn, so it covers whichever screen was
     * just entered (ADR-0008). */
    rg_ui_draw_transition(app->screen_frame, frame);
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
