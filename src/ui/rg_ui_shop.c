#include "ui/rg_ui_shop.h"

#include <stdio.h>

void rg_ui_shop_init(rg_ui_shop_t *state) {
    state->page = RG_UI_SHOP_PAGE_SKILLS;
    state->column = RG_UI_SHOP_COLUMN_OFFERS;
    state->row = 0;
    state->holding = false;
    state->hold_column = RG_UI_SHOP_COLUMN_OFFERS;
    state->hold_row = 0;
    state->armor_modal = false;
    state->armor_index = 0;
    state->gear_row = 0;
}

const rg_skill_def_t *rg_ui_shop_slot_skill(const rg_skill_shop_t *shop, const rg_player_t *player,
                                            int column, int row) {
    if (row < 0 || row >= RG_UI_SHOP_ROWS) {
        return NULL;
    }
    if (column == RG_UI_SHOP_COLUMN_OFFERS) {
        if (!rg_skill_shop_is_offer_slot_unlocked(shop, row)) {
            return NULL;
        }
        return shop->offers[row];
    }
    if (!rg_player_is_slot_unlocked(player, row)) {
        return NULL;
    }
    return rg_player_get_skill(player, row);
}

void rg_ui_shop_open_armor_modal(rg_ui_shop_t *state) {
    /* The reward belongs to the market flow: show it over the skills page even
     * if a merge were ever procced while the gear sheet is open. */
    state->page = RG_UI_SHOP_PAGE_SKILLS;
    state->armor_modal = true;
    state->armor_index = 0;
    state->holding = false;
}

void rg_ui_shop_close_armor_modal(rg_ui_shop_t *state) { state->armor_modal = false; }

static rg_ui_shop_command_t rg_ui_shop_handle_armor(rg_ui_shop_t *state, rg_ui_action_t action) {
    rg_ui_shop_command_t command = {RG_UI_SHOP_COMMAND_NONE, -1, -1};

    switch (action) {
    case RG_UI_ACTION_LEFT:
        if (state->armor_index > 0) {
            state->armor_index--;
        }
        break;
    case RG_UI_ACTION_RIGHT:
        if (state->armor_index < RG_UI_SHOP_ARMOR_CHOICES - 1) {
            state->armor_index++;
        }
        break;
    case RG_UI_ACTION_CONFIRM:
    case RG_UI_ACTION_FIGHT:
        command.kind = RG_UI_SHOP_COMMAND_CONFIRM_ARMOR;
        command.src_row = state->armor_index;
        break;
    default:
        break;
    }
    return command;
}

/* The gear page is a sheet, not a market: it only moves its own cursor (and
 * still honours the fight shortcut, so ENTER works on either page). */
static rg_ui_shop_command_t rg_ui_shop_handle_gear(rg_ui_shop_t *state, rg_ui_action_t action) {
    rg_ui_shop_command_t command = {RG_UI_SHOP_COMMAND_NONE, -1, -1};

    switch (action) {
    case RG_UI_ACTION_UP:
    case RG_UI_ACTION_LEFT:
        if (state->gear_row > 0) {
            state->gear_row--;
        }
        break;
    case RG_UI_ACTION_DOWN:
    case RG_UI_ACTION_RIGHT:
        if (state->gear_row < RG_ARMOR_SLOT_COUNT - 1) {
            state->gear_row++;
        }
        break;
    case RG_UI_ACTION_FIGHT:
        command.kind = RG_UI_SHOP_COMMAND_FIGHT;
        break;
    default:
        break;
    }
    return command;
}

rg_ui_shop_command_t rg_ui_shop_handle(rg_ui_shop_t *state, rg_ui_action_t action,
                                       const rg_skill_shop_t *shop, const rg_player_t *player) {
    rg_ui_shop_command_t command = {RG_UI_SHOP_COMMAND_NONE, -1, -1};

    if (state->armor_modal) {
        return rg_ui_shop_handle_armor(state, action);
    }

    switch (action) {
    case RG_UI_ACTION_NEXT_PANEL:
        state->page = RG_UI_SHOP_PAGE_GEAR;
        return command;
    case RG_UI_ACTION_PREV_PANEL:
        state->page = RG_UI_SHOP_PAGE_SKILLS;
        return command;
    default:
        break;
    }

    if (state->page == RG_UI_SHOP_PAGE_GEAR) {
        return rg_ui_shop_handle_gear(state, action);
    }

    switch (action) {
    case RG_UI_ACTION_LEFT:
        if (state->row > 0) {
            state->row--;
        }
        break;
    case RG_UI_ACTION_RIGHT:
        if (state->row < RG_UI_SHOP_ROWS - 1) {
            state->row++;
        }
        break;
    case RG_UI_ACTION_UP:
    case RG_UI_ACTION_DOWN:
        /* The original toggles between the offer and build columns. */
        state->column = (state->column == RG_UI_SHOP_COLUMN_OFFERS) ? RG_UI_SHOP_COLUMN_BUILD
                                                                    : RG_UI_SHOP_COLUMN_OFFERS;
        break;
    case RG_UI_ACTION_CONFIRM:
        if (state->holding) {
            int hold_column = state->hold_column;
            int hold_row = state->hold_row;

            state->holding = false;
            if (state->column == hold_column && state->row == state->hold_row) {
                break; /* Released on the same slot: no transfer. */
            }
            command.src_row = hold_row;
            command.dst_row = state->row;
            if (hold_column == RG_UI_SHOP_COLUMN_OFFERS &&
                state->column == RG_UI_SHOP_COLUMN_BUILD) {
                command.kind = RG_UI_SHOP_COMMAND_BUY;
            } else if (state->column == RG_UI_SHOP_COLUMN_OFFERS) {
                command.kind = RG_UI_SHOP_COMMAND_SELL; /* build -> offers sells */
            } else {
                command.kind = RG_UI_SHOP_COMMAND_SWAP_BUILD;
            }
        } else if (rg_ui_shop_slot_skill(shop, player, state->column, state->row) != NULL) {
            state->holding = true;
            state->hold_column = state->column;
            state->hold_row = state->row;
        }
        break;
    case RG_UI_ACTION_SELL:
        if (state->column == RG_UI_SHOP_COLUMN_BUILD &&
            rg_ui_shop_slot_skill(shop, player, RG_UI_SHOP_COLUMN_BUILD, state->row) != NULL) {
            command.kind = RG_UI_SHOP_COMMAND_SELL;
            command.src_row = state->row;
            if (state->holding && state->hold_column == RG_UI_SHOP_COLUMN_BUILD &&
                state->hold_row == state->row) {
                state->holding = false;
            }
        }
        break;
    case RG_UI_ACTION_REFRESH:
        command.kind = RG_UI_SHOP_COMMAND_REFRESH;
        break;
    case RG_UI_ACTION_FIGHT:
        command.kind = RG_UI_SHOP_COMMAND_FIGHT;
        break;
    default:
        break;
    }

    return command;
}

const char *rg_ui_shop_slot_abbrev(rg_armor_slot_t slot) {
    switch (slot) {
    case RG_ARMOR_SLOT_HELMET:
        return "HLM";
    case RG_ARMOR_SLOT_CHEST:
        return "CHS";
    case RG_ARMOR_SLOT_LEGS:
        return "LEG";
    case RG_ARMOR_SLOT_BOOTS:
        return "BOT";
    case RG_ARMOR_SLOT_WEAPON1:
        return "W1";
    case RG_ARMOR_SLOT_WEAPON2:
        return "W2";
    default:
        return "?";
    }
}

int rg_ui_shop_format_equip(char *buf, int size, rg_armor_slot_t slot, const rg_armor_t *item) {
    if (size <= 0) {
        return 0;
    }
    return snprintf(buf, (size_t)size, "%s %s", rg_ui_shop_slot_abbrev(slot),
                    item != NULL ? item->display_name : "-");
}
