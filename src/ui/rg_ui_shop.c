#include "ui/rg_ui_shop.h"

#include <stdio.h>

#include "ui/rg_ui_fx.h"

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
    state->move_frame = RG_FX_NEVER;
    state->move_dir = 0;
    state->action_frame = RG_FX_NEVER;
    state->action_kind = RG_UI_SHOP_COMMAND_NONE;
    state->action_row = -1;
    state->action_dst_row = -1;
    state->action_column = RG_UI_SHOP_COLUMN_OFFERS;
    state->shown_skill_points = 0;
    state->details = false;
    state->traits_focused = false;
    state->trait_index = 0;
    state->trait_count = 0;
}

rg_ui_shop_cursor_t rg_ui_shop_cursor(const rg_ui_shop_t *state) {
    rg_ui_shop_cursor_t cursor;

    cursor.page = state->page;
    cursor.column = state->column;
    cursor.row = state->row;
    cursor.gear_row = state->gear_row;
    return cursor;
}

void rg_ui_shop_note_move(rg_ui_shop_t *state, rg_ui_shop_cursor_t before, uint64_t frame) {
    int before_pos;
    int after_pos;

    if (before.page != state->page) {
        /* A page flip is a bigger jump than a row step: always lean "forward". */
        state->move_dir = (state->page > before.page) ? 1 : -1;
        state->move_frame = frame;
        return;
    }
    if (state->page == RG_UI_SHOP_PAGE_GEAR) {
        if (state->gear_row == before.gear_row) {
            return;
        }
        before_pos = before.gear_row;
        after_pos = state->gear_row;
    } else {
        if (state->row == before.row && state->column == before.column) {
            return;
        }
        /* Column toggles count as a downward hop, matching the original. */
        before_pos = before.row + before.column * RG_UI_SHOP_ROWS;
        after_pos = state->row + state->column * RG_UI_SHOP_ROWS;
    }
    state->move_dir = (after_pos > before_pos) ? 1 : -1;
    state->move_frame = frame;
}

void rg_ui_shop_note_action(rg_ui_shop_t *state, rg_ui_shop_command_t command, uint64_t frame) {
    if (command.kind == RG_UI_SHOP_COMMAND_NONE) {
        return;
    }
    state->action_frame = frame;
    state->action_kind = command.kind;
    state->action_row = command.src_row;
    state->action_dst_row = command.dst_row;
    state->action_column = state->column;
}

void rg_ui_shop_animate(rg_ui_shop_t *state, const rg_skill_shop_t *shop, uint64_t frame) {
    int target;
    int distance;
    int step;

    (void)frame;
    if (shop == NULL) {
        return;
    }
    target = shop->skill_points;
    if (state->shown_skill_points == target) {
        return;
    }
    /* Converge in a fixed number of frames whatever the gap, so a big purchase
     * still ticks rather than jumps, and a small one settles quickly. */
    distance = target - state->shown_skill_points;
    step = (distance < 0) ? -distance : distance;
    step = step / RG_UI_SHOP_SP_TICK_FRAMES + 1;
    state->shown_skill_points = rg_fx_approach(state->shown_skill_points, target, step);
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

int rg_ui_shop_build_trait_list(const rg_player_t *player, int *out_ids, int max_count) {
    int i;
    int count = 0;

    if (player == NULL || out_ids == NULL || max_count <= 0) {
        return 0;
    }

    for (i = 0; i < RG_MAX_CLASSES && count < max_count; i++) {
        if (rg_player_build_class_count(player, i) > 0) {
            out_ids[count++] = i;
        }
    }

    if (count == 0) {
        for (i = 0; i < player->active_class_count && count < max_count; i++) {
            int cid = player->active_classes[i];
            if (cid >= 0 && cid < RG_MAX_CLASSES) {
                out_ids[count++] = cid;
            }
        }
    }

    return count;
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

    {
        int trait_ids[RG_MAX_CLASSES];
        state->trait_count = rg_ui_shop_build_trait_list(player, trait_ids, RG_MAX_CLASSES);
    }

    switch (action) {
    case RG_UI_ACTION_LEFT:
        if (state->traits_focused) {
            if (state->trait_index == 0) {
                state->traits_focused = false;
                state->column = RG_UI_SHOP_COLUMN_BUILD;
                state->row = RG_UI_SHOP_ROWS - 1;
            } else {
                state->trait_index--;
            }
        } else if (state->row > 0) {
            state->row--;
        }
        break;
    case RG_UI_ACTION_RIGHT:
        if (state->traits_focused) {
            state->traits_focused = false;
            state->column = RG_UI_SHOP_COLUMN_BUILD;
            state->row = RG_UI_SHOP_ROWS - 1;
        } else if (state->row < RG_UI_SHOP_ROWS - 1) {
            state->row++;
        }
        break;
    case RG_UI_ACTION_UP:
        if (state->traits_focused) {
            if (state->trait_index == 0) {
                state->traits_focused = false;
                state->column = RG_UI_SHOP_COLUMN_BUILD;
                state->row = RG_UI_SHOP_ROWS - 1;
            } else {
                state->trait_index--;
            }
        } else if (state->column == RG_UI_SHOP_COLUMN_OFFERS) {
            state->column = RG_UI_SHOP_COLUMN_BUILD;
        } else { /* in BUILD */
            state->column = RG_UI_SHOP_COLUMN_OFFERS;
        }
        break;
    case RG_UI_ACTION_DOWN:
        if (state->traits_focused) {
            if (state->trait_index < state->trait_count - 1) {
                state->trait_index++;
            }
        } else if (state->column == RG_UI_SHOP_COLUMN_BUILD) {
            if (state->row == RG_UI_SHOP_ROWS - 1 && state->trait_count > 0) {
                state->traits_focused = true;
                state->trait_index = 0;
            } else {
                state->column = RG_UI_SHOP_COLUMN_OFFERS;
            }
        } else {
            state->column = RG_UI_SHOP_COLUMN_BUILD;
        }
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
