#include <string.h>

#include "gameplay/rg_player.h"
#include "gameplay/rg_skill_pool.h"
#include "gameplay/rg_skill_shop.h"
#include "tests/rg_db.h"
#include "tests/rg_test.h"
#include "ui/rg_ui_shop.h"

/*
 * The shop kernel reads gameplay state (offers, build, unlocks) but must never
 * mutate it: every interaction returns a command the platform applies. These
 * tests exercise the cursor, the select-then-place transfers and the armour
 * modal against a real Novice run built from the shipped balance data.
 */

typedef struct {
    rg_database_t db;
    rg_player_t player;
    rg_skill_pool_t pool;
    rg_skill_shop_t shop;
    rg_rng_t rng;
} rg_shop_fixture_t;

static void fixture_init(rg_shop_fixture_t *f, bool populate) {
    RG_CHECK(rg_test_load_database(&f->db));
    rg_rng_seed(&f->rng, 1234u);
    rg_player_create_novice(&f->player, &f->db, &f->rng, "human");
    rg_skill_pool_create_default(&f->pool, &f->db);
    rg_skill_shop_init(&f->shop, &f->player, &f->pool, &f->db, &f->db.config);
    if (populate) {
        rg_skill_shop_populate_offers(&f->shop, &f->rng);
    }
}

static const rg_skill_def_t *first_base_skill(const rg_database_t *db) {
    int count = rg_database_base_skill_count(db);
    const int *ids = rg_database_base_skill_ids(db);

    return count > 0 ? rg_database_get_skill(db, ids[0]) : NULL;
}

static int first_offer_row(const rg_skill_shop_t *shop) {
    int i;

    for (i = 0; i < RG_UI_SHOP_ROWS; i++) {
        if (rg_skill_shop_is_offer_slot_unlocked(shop, i) && shop->offers[i] != NULL) {
            return i;
        }
    }
    return -1;
}

static void init_defaults(void) {
    rg_ui_shop_t state;

    rg_ui_shop_init(&state);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_MARKET);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_OFFERS);
    RG_CHECK_EQ_INT(state.row, 0);
    RG_CHECK_EQ_INT(state.gear_row, 0);
    RG_CHECK_EQ_INT(state.trait_index, 0);
    RG_CHECK_EQ_INT(state.trait_count, 0);
    RG_CHECK(!state.holding);
    RG_CHECK(!state.armor_modal);
    RG_CHECK_EQ_INT(state.armor_index, 0);
}

static void cursor_clamps_and_toggles(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    int i;

    fixture_init(&f, false);
    rg_ui_shop_init(&state);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_RIGHT, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.row, RG_UI_SHOP_ROWS - 1);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_LEFT, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.row, 0);

    rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_BUILD);
    rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_OFFERS);
    rg_ui_shop_handle(&state, RG_UI_ACTION_DOWN, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_BUILD);
}

static void page_tabs_wrap_around_and_keep_independent_cursors(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);

    /* NEXT_PANEL cycles MARKET -> HERO -> GEAR -> MARKET. */
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_NEXT_PANEL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_HERO);

    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_NEXT_PANEL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_GEAR);

    /* The gear cursor moves independently of the market cursor. */
    state.row = 3;
    rg_ui_shop_handle(&state, RG_UI_ACTION_DOWN, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.gear_row, 1);
    RG_CHECK_EQ_INT(state.row, 3);

    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_NEXT_PANEL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_MARKET);

    /* PREV_PANEL cycles MARKET -> GEAR -> HERO -> MARKET. */
    rg_ui_shop_handle(&state, RG_UI_ACTION_PREV_PANEL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_GEAR);
    rg_ui_shop_handle(&state, RG_UI_ACTION_PREV_PANEL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_HERO);
    rg_ui_shop_handle(&state, RG_UI_ACTION_PREV_PANEL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_MARKET);
}

static void hero_traits_navigates_and_fight_still_works(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    int i;
    int added = 0;

    fixture_init(&f, true);
    /* Put two skills from distinct classes into the player's build so at least
     * two traits are active. */
    for (i = 0; i < f.db.skill_count && added < 2; i++) {
        const rg_skill_def_t *s = &f.db.skills[i];
        if (s->class_id >= 0 && s->class_id < RG_MAX_CLASSES &&
            rg_player_build_class_count(&f.player, s->class_id) == 0) {
            rg_player_set_skill(&f.player, added, s);
            added++;
        }
    }

    rg_ui_shop_init(&state);
    rg_ui_shop_handle(&state, RG_UI_ACTION_NEXT_PANEL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_HERO);

    rg_ui_shop_handle(&state, RG_UI_ACTION_DOWN, &f.shop, &f.player);
    RG_CHECK(state.trait_count >= 2);
    RG_CHECK_EQ_INT(state.trait_index, 1);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_DOWN, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.trait_index, state.trait_count - 1);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.trait_index, 0);

    /* Market actions are inert on HERO, but ENTER still starts a fight. */
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_SELL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_REFRESH, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_FIGHT, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_FIGHT);
}

static void gear_cursor_clamps_and_fight_still_works(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    int i;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);
    rg_ui_shop_handle(&state, RG_UI_ACTION_PREV_PANEL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.page, RG_UI_SHOP_PAGE_GEAR);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_DOWN, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.gear_row, RG_PLAYER_EQUIPMENT_SLOTS - 1);

    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.gear_row, 0);

    /* Market actions are inert on the gear page, but ENTER still starts a fight. */
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_SELL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_REFRESH, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_FIGHT, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_FIGHT);
}

static void confirm_on_empty_or_locked_does_not_hold(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;

    fixture_init(&f, false); /* no offers drawn */
    rg_ui_shop_init(&state);

    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK(!state.holding);

    /* The fifth offer slot is locked at level 1. */
    state.row = RG_UI_SHOP_ROWS - 1;
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK(!state.holding);
}

static void hold_offer_then_place_emits_buy(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;
    int offer;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);
    offer = first_offer_row(&f.shop);
    RG_CHECK(offer >= 0);
    if (offer < 0) {
        return;
    }

    state.row = offer;
    command = rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK(state.holding);
    RG_CHECK_EQ_INT(state.hold_column, RG_UI_SHOP_COLUMN_OFFERS);
    RG_CHECK_EQ_INT(state.hold_row, offer);

    rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_BUILD);
    state.row = 1;

    command = rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_BUY);
    RG_CHECK_EQ_INT(command.src_row, offer);
    RG_CHECK_EQ_INT(command.dst_row, 1);
    RG_CHECK(!state.holding);
}

static void same_cell_release_emits_nothing(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    int offer;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);
    offer = first_offer_row(&f.shop);
    RG_CHECK(offer >= 0);
    if (offer < 0) {
        return;
    }

    state.row = offer;
    rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK(state.holding);

    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);
    RG_CHECK(!state.holding);
}

static void build_to_offers_sells(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;

    fixture_init(&f, true);
    rg_player_set_skill(&f.player, 0, first_base_skill(&f.db));
    rg_ui_shop_init(&state);

    state.column = RG_UI_SHOP_COLUMN_BUILD;
    state.row = 0;
    rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK(state.holding);

    rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_OFFERS);
    state.row = 0;

    command = rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_SELL);
    RG_CHECK_EQ_INT(command.src_row, 0);
    RG_CHECK(!state.holding);
}

static void build_to_build_swaps(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;

    fixture_init(&f, true);
    rg_player_set_skill(&f.player, 0, first_base_skill(&f.db));
    rg_player_set_skill(&f.player, 1, first_base_skill(&f.db));
    rg_ui_shop_init(&state);

    state.column = RG_UI_SHOP_COLUMN_BUILD;
    state.row = 0;
    rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    state.row = 1;
    command = rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_SWAP_BUILD);
    RG_CHECK_EQ_INT(command.src_row, 0);
    RG_CHECK_EQ_INT(command.dst_row, 1);
}

static void sell_action_targets_the_build_slot(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;

    fixture_init(&f, true);
    rg_player_set_skill(&f.player, 2, first_base_skill(&f.db));
    rg_ui_shop_init(&state);

    /* Selling from the offers column does nothing. */
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_SELL, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_NONE);

    state.column = RG_UI_SHOP_COLUMN_BUILD;
    state.row = 2;
    command = rg_ui_shop_handle(&state, RG_UI_ACTION_SELL, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_SELL);
    RG_CHECK_EQ_INT(command.src_row, 2);
}

static void refresh_and_fight_emit_commands(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);

    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_REFRESH, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_REFRESH);
    RG_CHECK_EQ_INT(rg_ui_shop_handle(&state, RG_UI_ACTION_FIGHT, &f.shop, &f.player).kind,
                    RG_UI_SHOP_COMMAND_FIGHT);
}

static void armor_modal_selects_an_index(void) {
    rg_shop_fixture_t f;
    rg_ui_shop_t state;
    rg_ui_shop_command_t command;
    int i;

    fixture_init(&f, true);
    rg_ui_shop_init(&state);
    state.holding = true; /* opening the modal clears any held slot */

    rg_ui_shop_open_armor_modal(&state);
    RG_CHECK(state.armor_modal);
    RG_CHECK(!state.holding);
    RG_CHECK_EQ_INT(state.armor_index, 0);

    rg_ui_shop_handle(&state, RG_UI_ACTION_LEFT, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.armor_index, 0);
    for (i = 0; i < 10; i++) {
        rg_ui_shop_handle(&state, RG_UI_ACTION_RIGHT, &f.shop, &f.player);
    }
    RG_CHECK_EQ_INT(state.armor_index, RG_UI_SHOP_ARMOR_CHOICES - 1);

    /* The cursor must not move while the modal is open. */
    rg_ui_shop_handle(&state, RG_UI_ACTION_UP, &f.shop, &f.player);
    RG_CHECK_EQ_INT(state.column, RG_UI_SHOP_COLUMN_OFFERS);

    command = rg_ui_shop_handle(&state, RG_UI_ACTION_CONFIRM, &f.shop, &f.player);
    RG_CHECK_EQ_INT(command.kind, RG_UI_SHOP_COMMAND_CONFIRM_ARMOR);
    RG_CHECK_EQ_INT(command.src_row, RG_UI_SHOP_ARMOR_CHOICES - 1);

    rg_ui_shop_close_armor_modal(&state);
    RG_CHECK(!state.armor_modal);
}

static void slot_skill_lookup_is_bounds_checked(void) {
    rg_shop_fixture_t f;
    const rg_skill_def_t *skill;

    fixture_init(&f, true);
    skill = first_base_skill(&f.db);
    rg_player_set_skill(&f.player, 0, skill);

    RG_CHECK_EQ_INT(rg_ui_shop_slot_skill(&f.shop, &f.player, RG_UI_SHOP_COLUMN_BUILD, 0) == skill,
                    1);
    RG_CHECK_EQ_INT(rg_ui_shop_slot_skill(&f.shop, &f.player, RG_UI_SHOP_COLUMN_BUILD, -1) == NULL,
                    1);
    RG_CHECK_EQ_INT(
        rg_ui_shop_slot_skill(&f.shop, &f.player, RG_UI_SHOP_COLUMN_BUILD, RG_UI_SHOP_ROWS) == NULL,
        1);
    /* The fifth offer slot is locked at level 1, even if an offer were present. */
    RG_CHECK_EQ_INT(rg_ui_shop_slot_skill(&f.shop, &f.player, RG_UI_SHOP_COLUMN_OFFERS,
                                          RG_UI_SHOP_ROWS - 1) == NULL,
                    1);
}

static void equip_line_formats_slot_and_item(void) {
    rg_armor_t item;
    char buf[48];

    memset(&item, 0, sizeof(item));
    strcpy(item.display_name, "Iron helm");

    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_HELMET), "HLM");
    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_CHEST), "CHS");
    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_LEGS), "LEG");
    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_BOOTS), "BOT");
    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_WEAPON1), "W1");
    RG_CHECK_STR_EQ(rg_ui_shop_slot_abbrev(RG_ARMOR_SLOT_WEAPON2), "W2");

    rg_ui_shop_format_equip(buf, (int)sizeof(buf), RG_ARMOR_SLOT_HELMET, &item);
    RG_CHECK_STR_EQ(buf, "HLM Iron helm");

    rg_ui_shop_format_equip(buf, (int)sizeof(buf), RG_ARMOR_SLOT_WEAPON2, NULL);
    RG_CHECK_STR_EQ(buf, "W2 -");

    /* A truncated buffer still NUL-terminates and reports the full length. */
    RG_CHECK_EQ_INT(rg_ui_shop_format_equip(buf, 4, RG_ARMOR_SLOT_HELMET, &item), 13);
    RG_CHECK_STR_EQ(buf, "HLM");
    RG_CHECK_EQ_INT(rg_ui_shop_format_equip(buf, 0, RG_ARMOR_SLOT_HELMET, &item), 0);
}

int main(void) {
    RG_RUN(init_defaults);
    RG_RUN(cursor_clamps_and_toggles);
    RG_RUN(page_tabs_wrap_around_and_keep_independent_cursors);
    RG_RUN(hero_traits_navigates_and_fight_still_works);
    RG_RUN(gear_cursor_clamps_and_fight_still_works);
    RG_RUN(confirm_on_empty_or_locked_does_not_hold);
    RG_RUN(hold_offer_then_place_emits_buy);
    RG_RUN(same_cell_release_emits_nothing);
    RG_RUN(build_to_offers_sells);
    RG_RUN(build_to_build_swaps);
    RG_RUN(sell_action_targets_the_build_slot);
    RG_RUN(refresh_and_fight_emit_commands);
    RG_RUN(armor_modal_selects_an_index);
    RG_RUN(slot_skill_lookup_is_bounds_checked);
    RG_RUN(equip_line_formats_slot_and_item);
    return rg_test_report();
}
