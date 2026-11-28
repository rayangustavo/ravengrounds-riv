/*
 * Presentation stamps (ADR-0008). Every screen kernel carries a small amount
 * of animation state: the frame its cursor last moved, when a command fired,
 * the eased read-outs. This suite pins the contract those fields have to keep
 * for a run to stay reproducible:
 *
 *   - a fresh kernel has *no* effect started, so the renderer rests;
 *   - a stamp is written only when the state genuinely changed;
 *   - a stamp is never written by anything but the explicit note_* calls;
 *   - the eased values converge on their target instead of jumping.
 *
 * Nothing here touches gameplay, and none of it is reachable from the output
 * card, which is what makes it safe to animate at all.
 */

#include <string.h>

#include "tests/rg_test.h"
#include "ui/rg_ui_battle.h"
#include "ui/rg_ui_class_draft.h"
#include "ui/rg_ui_fx.h"
#include "ui/rg_ui_race_select.h"
#include "ui/rg_ui_shop.h"

/* ------------------------------------------------------------------ race -- */

static void race_starts_with_no_effect_running(void) {
    rg_ui_race_select_t state;

    rg_ui_race_select_init(&state, "human");
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.open_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.move_dir, 0);
}

static void race_note_stamps_only_a_real_change(void) {
    rg_ui_race_select_t state;
    int before;

    rg_ui_race_select_init(&state, "human");
    before = state.selected_index;

    /* An action that moves nothing leaves every stamp alone. */
    rg_ui_race_select_note_action(&state, before, false, 100);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.open_frame == RG_FX_NEVER, 1);

    /* Opening the lore card stamps the card, not the cursor. */
    rg_ui_race_select_note_action(&state, before, false, 100);
    (void)rg_ui_race_select_handle(&state, RG_UI_ACTION_CONFIRM);
    rg_ui_race_select_note_action(&state, before, false, 120);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.open_frame, 120);
}

static void race_move_carries_a_direction(void) {
    rg_ui_race_select_t state;
    int count = rg_ui_race_select_count();
    int before;

    if (count < 2) {
        return;
    }
    rg_ui_race_select_init(&state, rg_race_get_by_index(0)->id);
    before = state.selected_index;

    (void)rg_ui_race_select_handle(&state, RG_UI_ACTION_DOWN);
    rg_ui_race_select_note_action(&state, before, false, 50);
    RG_CHECK_EQ_INT(state.selected_index, 1);
    RG_CHECK_EQ_INT(state.move_dir, 1);
    RG_CHECK_EQ_INT(state.move_frame, 50);

    before = state.selected_index;
    (void)rg_ui_race_select_handle(&state, RG_UI_ACTION_UP);
    rg_ui_race_select_note_action(&state, before, false, 60);
    RG_CHECK_EQ_INT(state.move_dir, -1);
    RG_CHECK_EQ_INT(state.move_frame, 60);
}

/* ------------------------------------------------------------------ shop -- */

static void shop_starts_with_no_effect_running(void) {
    rg_ui_shop_t state;

    rg_ui_shop_init(&state);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.action_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.move_dir, 0);
    RG_CHECK_EQ_INT(state.action_kind, RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(state.action_row, -1);
    RG_CHECK_EQ_INT(state.action_dst_row, -1);
    RG_CHECK_EQ_INT(state.shown_skill_points, 0);
}

static void shop_cursor_snapshot_matches_the_state(void) {
    rg_ui_shop_t state;
    rg_ui_shop_cursor_t cursor;

    rg_ui_shop_init(&state);
    cursor = rg_ui_shop_cursor(&state);
    RG_CHECK_EQ_INT(cursor.page, RG_UI_SHOP_PAGE_MARKET);
    RG_CHECK_EQ_INT(cursor.column, RG_UI_SHOP_COLUMN_OFFERS);
    RG_CHECK_EQ_INT(cursor.row, 0);
    RG_CHECK_EQ_INT(cursor.gear_row, 0);

    state.row = 3;
    state.column = RG_UI_SHOP_COLUMN_BUILD;
    cursor = rg_ui_shop_cursor(&state);
    RG_CHECK_EQ_INT(cursor.row, 3);
    RG_CHECK_EQ_INT(cursor.column, RG_UI_SHOP_COLUMN_BUILD);
}

static void shop_note_move_stamps_the_cursor_only_when_it_moves(void) {
    rg_ui_shop_t state;
    rg_ui_shop_cursor_t before;

    rg_ui_shop_init(&state);
    before = rg_ui_shop_cursor(&state);
    rg_ui_shop_note_move(&state, before, 90);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);

    state.row = 2;
    rg_ui_shop_note_move(&state, before, 91);
    RG_CHECK_EQ_INT(state.move_frame, 91);
    RG_CHECK_EQ_INT(state.move_dir, 1);

    before = rg_ui_shop_cursor(&state);
    state.row = 0;
    rg_ui_shop_note_move(&state, before, 92);
    RG_CHECK_EQ_INT(state.move_dir, -1);
    RG_CHECK_EQ_INT(state.move_frame, 92);
}

static void shop_note_move_treats_a_page_flip_as_forward(void) {
    rg_ui_shop_t state;
    rg_ui_shop_cursor_t before;

    rg_ui_shop_init(&state);
    before = rg_ui_shop_cursor(&state);
    state.page = RG_UI_SHOP_PAGE_HERO_GEAR;
    rg_ui_shop_note_move(&state, before, 7);
    RG_CHECK_EQ_INT(state.move_frame, 7);
    RG_CHECK_EQ_INT(state.move_dir, 1);
}

static void shop_note_action_ignores_a_non_command(void) {
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;

    rg_ui_shop_init(&state);
    command.kind = RG_UI_SHOP_COMMAND_NONE;
    command.src_row = 2;
    command.dst_row = 4;
    rg_ui_shop_note_action(&state, command, 33);
    RG_CHECK_EQ_INT(state.action_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.action_row, -1);
}

static void shop_note_action_records_what_it_touched(void) {
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;

    rg_ui_shop_init(&state);
    state.column = RG_UI_SHOP_COLUMN_OFFERS;
    command.kind = RG_UI_SHOP_COMMAND_BUY;
    command.src_row = 1;
    command.dst_row = 3;
    rg_ui_shop_note_action(&state, command, 44);
    RG_CHECK_EQ_INT(state.action_frame, 44);
    RG_CHECK_EQ_INT(state.action_kind, RG_UI_SHOP_COMMAND_BUY);
    RG_CHECK_EQ_INT(state.action_row, 1);
    RG_CHECK_EQ_INT(state.action_dst_row, 3);
    RG_CHECK_EQ_INT(state.action_column, RG_UI_SHOP_COLUMN_OFFERS);
}

static void shop_sp_counter_converges_instead_of_jumping(void) {
    rg_ui_shop_t state;
    rg_skill_shop_t shop;
    int i;

    memset(&shop, 0, sizeof(shop));
    rg_ui_shop_init(&state);

    /* From nothing to the first purse: the counter ticks towards the target,
     * it does not snap to it on the opening frame. */
    shop.skill_points = 120;
    rg_ui_shop_animate(&state, &shop, 0);
    RG_CHECK(state.shown_skill_points > 0 && state.shown_skill_points < 120);

    for (i = 0; i < 64 && state.shown_skill_points != shop.skill_points; i++) {
        rg_ui_shop_animate(&state, &shop, (uint64_t)(1 + i));
    }
    RG_CHECK_EQ_INT(state.shown_skill_points, 120);

    /* A drop must be walked down, never teleported. */
    shop.skill_points = 60;
    rg_ui_shop_animate(&state, &shop, 65);
    RG_CHECK(state.shown_skill_points > 60 && state.shown_skill_points < 120);

    for (i = 0; i < 64 && state.shown_skill_points != shop.skill_points; i++) {
        rg_ui_shop_animate(&state, &shop, (uint64_t)(66 + i));
    }
    RG_CHECK_EQ_INT(state.shown_skill_points, 60);
}

static void shop_sp_counter_also_climbs(void) {
    rg_ui_shop_t state;
    rg_skill_shop_t shop;
    int i;

    memset(&shop, 0, sizeof(shop));
    rg_ui_shop_init(&state);
    shop.skill_points = 0;
    rg_ui_shop_animate(&state, &shop, 0);
    RG_CHECK_EQ_INT(state.shown_skill_points, 0);

    shop.skill_points = 90;
    for (i = 0; i < 64 && state.shown_skill_points != shop.skill_points; i++) {
        rg_ui_shop_animate(&state, &shop, (uint64_t)(1 + i));
    }
    RG_CHECK_EQ_INT(state.shown_skill_points, 90);
}

/* ------------------------------------------------------------------ draft -- */

static void draft_starts_with_no_effect_running(void) {
    rg_ui_class_draft_t state;

    rg_ui_class_draft_init(&state);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.enter_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.confirm_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.move_dir, 0);
}

static void draft_enter_and_move_are_stamped_separately(void) {
    rg_ui_class_draft_t state;
    const int ids[RG_UI_CLASS_DRAFT_MAX] = {1, 2, 3};
    int before;

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, RG_UI_CLASS_DRAFT_MAX);
    rg_ui_class_draft_enter(&state, 80);
    RG_CHECK_EQ_INT(state.enter_frame, 80);

    before = state.selected;
    (void)rg_ui_class_draft_handle(&state, RG_UI_ACTION_RIGHT);
    rg_ui_class_draft_note_action(&state, before, RG_UI_CLASS_DRAFT_NONE, 85);
    RG_CHECK_EQ_INT(state.selected, 1);
    RG_CHECK_EQ_INT(state.move_dir, 1);
    RG_CHECK_EQ_INT(state.move_frame, 85);
    RG_CHECK_EQ_INT(state.confirm_frame == RG_FX_NEVER, 1);
}

static void draft_a_pick_stamps_the_confirm_not_the_move(void) {
    rg_ui_class_draft_t state;
    const int ids[RG_UI_CLASS_DRAFT_MAX] = {1, 2, 3};
    rg_ui_class_draft_result_t result;

    rg_ui_class_draft_init(&state);
    rg_ui_class_draft_set_choices(&state, ids, RG_UI_CLASS_DRAFT_MAX);

    result = rg_ui_class_draft_handle(&state, RG_UI_ACTION_CONFIRM);
    rg_ui_class_draft_note_action(&state, state.selected, result, 99);
    RG_CHECK_EQ_INT(result, RG_UI_CLASS_DRAFT_PICK);
    RG_CHECK_EQ_INT(state.confirm_frame, 99);
    RG_CHECK_EQ_INT(state.move_frame == RG_FX_NEVER, 1);
}

/* ----------------------------------------------------------------- battle -- */

static void battle_starts_with_no_effect_running(void) {
    rg_ui_battle_t state;
    int i;

    rg_ui_battle_init(&state);
    RG_CHECK_EQ_INT(state.enter_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.result_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.floats_spawned_frame == RG_FX_NEVER, 1);
    RG_CHECK_EQ_INT(state.shown_player_hp == 0, 1);
    RG_CHECK_EQ_INT(state.shown_enemy_hp == 0, 1);
    RG_CHECK_EQ_INT(state.shown_player_mp == 0, 1);
    RG_CHECK_EQ_INT(state.shown_enemy_mp == 0, 1);
    RG_CHECK_EQ_INT(state.chip_player_hp == 0, 1);
    RG_CHECK_EQ_INT(state.chip_enemy_hp == 0, 1);
    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        RG_CHECK(!state.floats[i].active);
    }
}

static void battle_enter_stamps_the_screen(void) {
    rg_ui_battle_t state;

    rg_ui_battle_init(&state);
    rg_ui_battle_enter(&state, 250);
    RG_CHECK_EQ_INT(state.enter_frame, 250);
    /* Gauges still rest empty so they fill in from zero. */
    RG_CHECK_EQ_INT(state.shown_player_hp == 0, 1);
}

static void battle_record_stamps_only_with_a_frame(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result;

    memset(&result, 0, sizeof(result));
    result.turn_number = 3;
    result.outcome = RG_BATTLE_IN_PROGRESS;

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, &result, false, RG_FX_NEVER);
    RG_CHECK(state.has_result);
    RG_CHECK_EQ_INT(state.result_frame == RG_FX_NEVER, 1);

    rg_ui_battle_record(&state, &result, false, 17);
    RG_CHECK_EQ_INT(state.result_frame, 17);
}

static void battle_animate_seeds_floats_once_per_turn(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result;
    int i;

    memset(&result, 0, sizeof(result));
    result.turn_number = 1;
    result.outcome = RG_BATTLE_IN_PROGRESS;
    result.damage_event_count = 2;
    strcpy(result.damage_events[0].target, "enemy");
    result.damage_events[0].hp_damage = rg_fx_from_int(12);
    strcpy(result.damage_events[1].target, "player");
    result.damage_events[1].hp_damage = rg_fx_from_int(5);

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, &result, false, 30);
    rg_ui_battle_animate(&state, NULL, 30);

    RG_CHECK(state.floats[0].active);
    RG_CHECK(state.floats[0].on_enemy);
    RG_CHECK_EQ_INT(state.floats[0].lane, 0);
    RG_CHECK(state.floats[1].active);
    RG_CHECK(!state.floats[1].on_enemy);
    RG_CHECK_EQ_INT(state.floats_spawned_frame, 30);

    /* Advancing past the same turn must not re-seed the pool. */
    state.floats[0].lane = 2;
    rg_ui_battle_animate(&state, NULL, 31);
    RG_CHECK_EQ_INT(state.floats[0].lane, 2);

    /* Every float retires once its own life is over, and stays retired. */
    for (i = 0; i <= RG_UI_BATTLE_FLOAT_FRAMES; i++) {
        rg_ui_battle_animate(&state, NULL, (uint64_t)(30 + i));
    }
    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        RG_CHECK(!state.floats[i].active);
    }
}

static void battle_animate_without_a_battle_leaves_the_gauges(void) {
    rg_ui_battle_t state;
    rg_turn_result_t result;

    memset(&result, 0, sizeof(result));
    result.turn_number = 2;
    result.outcome = RG_BATTLE_IN_PROGRESS;

    rg_ui_battle_init(&state);
    rg_ui_battle_record(&state, &result, false, 5);
    /* A NULL battle is legitimate mid-transition; the read-outs must not be
     * driven towards a value that does not exist. */
    rg_ui_battle_animate(&state, NULL, 6);
    RG_CHECK_EQ_INT(state.shown_player_hp == 0, 1);
    RG_CHECK_EQ_INT(state.shown_enemy_hp == 0, 1);
}

static void battle_gauges_converge_on_the_real_stats(void) {
    rg_ui_battle_t state;
    rg_battle_t battle;
    rg_player_t player;
    rg_enemy_t enemy;
    int i;

    memset(&battle, 0, sizeof(battle));
    memset(&player, 0, sizeof(player));
    memset(&enemy, 0, sizeof(enemy));
    player.stats.hp = rg_fx_from_int(100);
    player.stats.total_hp = rg_fx_from_int(100);
    enemy.stats.hp = rg_fx_from_int(40);
    battle.player = &player;
    battle.enemy = &enemy;

    rg_ui_battle_init(&state);
    for (i = 0; i < 400; i++) {
        rg_ui_battle_animate(&state, &battle, (uint64_t)i);
    }
    /* The read-outs land exactly on the stats — the proportional step has a
     * floor of one unit per frame, so it terminates rather than hovering. */
    RG_CHECK_EQ_INT(state.shown_player_hp, player.stats.hp);
    RG_CHECK_EQ_INT(state.shown_enemy_hp, enemy.stats.hp);
    /* Once the gauges stop, the delayed copies catch up exactly: no hairline
     * of red is left on a bar that is no longer moving. */
    RG_CHECK_EQ_INT(state.chip_player_hp, state.shown_player_hp);
    RG_CHECK_EQ_INT(state.chip_enemy_hp, state.shown_enemy_hp);
}

static void battle_gauges_drain_rather_than_jump(void) {
    rg_ui_battle_t state;
    rg_battle_t battle;
    rg_player_t player;
    rg_enemy_t enemy;
    int i;

    memset(&battle, 0, sizeof(battle));
    memset(&player, 0, sizeof(player));
    memset(&enemy, 0, sizeof(enemy));
    player.stats.hp = rg_fx_from_int(200);
    enemy.stats.hp = rg_fx_from_int(100);
    battle.player = &player;
    battle.enemy = &enemy;

    rg_ui_battle_init(&state);
    /* Let both read-outs settle at full health first. */
    for (i = 0; i < 400; i++) {
        rg_ui_battle_animate(&state, &battle, (uint64_t)i);
    }
    RG_CHECK_EQ_INT(state.shown_player_hp, player.stats.hp);
    RG_CHECK_EQ_INT(state.chip_player_hp, player.stats.hp);

    /* A hit lands: the bar walks towards the new value instead of teleporting,
     * and the chip — the bar as it was one beat ago — is still near the old
     * one, so the difference reads as a sliver of lost ground. */
    player.stats.hp = rg_fx_from_int(20);
    rg_ui_battle_animate(&state, &battle, 400);
    RG_CHECK(state.shown_player_hp > player.stats.hp);
    RG_CHECK(state.chip_player_hp >= state.shown_player_hp);

    /* The sliver is absorbed as the bar settles, and stays absorbed. */
    for (i = 0; i < 400; i++) {
        rg_ui_battle_animate(&state, &battle, (uint64_t)(401 + i));
    }
    RG_CHECK_EQ_INT(state.shown_player_hp, player.stats.hp);
    RG_CHECK_EQ_INT(state.chip_player_hp, state.shown_player_hp);
}

int main(void) {
    RG_RUN(race_starts_with_no_effect_running);
    RG_RUN(race_note_stamps_only_a_real_change);
    RG_RUN(race_move_carries_a_direction);

    RG_RUN(shop_starts_with_no_effect_running);
    RG_RUN(shop_cursor_snapshot_matches_the_state);
    RG_RUN(shop_note_move_stamps_the_cursor_only_when_it_moves);
    RG_RUN(shop_note_move_treats_a_page_flip_as_forward);
    RG_RUN(shop_note_action_ignores_a_non_command);
    RG_RUN(shop_note_action_records_what_it_touched);
    RG_RUN(shop_sp_counter_converges_instead_of_jumping);
    RG_RUN(shop_sp_counter_also_climbs);

    RG_RUN(draft_starts_with_no_effect_running);
    RG_RUN(draft_enter_and_move_are_stamped_separately);
    RG_RUN(draft_a_pick_stamps_the_confirm_not_the_move);

    RG_RUN(battle_starts_with_no_effect_running);
    RG_RUN(battle_enter_stamps_the_screen);
    RG_RUN(battle_record_stamps_only_with_a_frame);
    RG_RUN(battle_animate_seeds_floats_once_per_turn);
    RG_RUN(battle_animate_without_a_battle_leaves_the_gauges);
    RG_RUN(battle_gauges_converge_on_the_real_stats);
    RG_RUN(battle_gauges_drain_rather_than_jump);
    return rg_test_report();
}
