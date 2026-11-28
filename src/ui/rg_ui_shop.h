#ifndef RG_UI_SHOP_H
#define RG_UI_SHOP_H

#include <stdint.h>

#include "gameplay/rg_player.h"
#include "gameplay/rg_skill_shop.h"
#include "gameplay/rg_traits.h"
#include "ui/rg_ui.h"

/*
 * Shop screen kernel. Mirrors the keyboard model of the original `shop.gd`:
 * a two-column (offers / build) by five-row cursor, a "held" slot for
 * select-then-place transfers, and the armour reward modal.
 *
 * At the reference 240x136 the two columns cannot also host a readable skill
 * description and the equipment sheet, so the shop is split in two pages
 * (Tab / E / Q, or the gamepad shoulders): the skill market, whose description
 * spans the full screen width, and the read-only gear sheet.
 *
 * It reads gameplay state to decide what an action means, but never mutates it:
 * `rg_ui_shop_handle` returns a command the platform applies to `src/gameplay`
 * (ADR-0007). This keeps offers, build, SP and slot unlocks entirely owned by
 * the gameplay layer.
 */

#define RG_UI_SHOP_ROWS 5 /* matches RG_SHOP_OFFER_COUNT and the build cap */
#define RG_UI_SHOP_ARMOR_CHOICES 3

typedef enum {
    RG_UI_SHOP_PAGE_MARKET = 0, /* offers, rotation and full-width skill description */
    RG_UI_SHOP_PAGE_HERO = 1,   /* hero card, stats and navigable traits list */
    RG_UI_SHOP_PAGE_GEAR = 2,   /* the equipped armour and weapons */
    RG_UI_SHOP_PAGE_COUNT = 3
} rg_ui_shop_page_t;

typedef enum {
    RG_UI_SHOP_COLUMN_OFFERS = 0, /* the skill shop's offers */
    RG_UI_SHOP_COLUMN_BUILD = 1   /* the player's rotation */
} rg_ui_shop_column_t;

typedef enum {
    RG_UI_SHOP_COMMAND_NONE = 0,
    RG_UI_SHOP_COMMAND_BUY,         /* src offers -> dst build */
    RG_UI_SHOP_COMMAND_SELL,        /* sell the build skill at src_row */
    RG_UI_SHOP_COMMAND_SWAP_OFFERS, /* offers src_row <-> offers dst_row */
    RG_UI_SHOP_COMMAND_SWAP_BUILD,  /* build src_row <-> build dst_row */
    RG_UI_SHOP_COMMAND_REFRESH,
    RG_UI_SHOP_COMMAND_FIGHT,
    RG_UI_SHOP_COMMAND_CONFIRM_ARMOR /* equip armour choice `src_row` */
} rg_ui_shop_command_kind_t;

typedef struct {
    rg_ui_shop_command_kind_t kind;
    int src_row;
    int dst_row;
} rg_ui_shop_command_t;

/*
 * A snapshot of the shop's cursor, taken before an action is handled so
 * `rg_ui_shop_note_move` can tell whether it actually moved (ADR-0008).
 */
typedef struct {
    int page;
    int column;
    int row;
    int gear_row;
    int trait_index;
} rg_ui_shop_cursor_t;

/* Frames the shop's SP read-out keeps ticking after a purchase or sale, so a
 * change of purse reads as a count instead of a jump. */
#define RG_UI_SHOP_SP_TICK_FRAMES 8

typedef struct {
    int page;   /* rg_ui_shop_page_t: the visible shop page */
    int column; /* rg_ui_shop_column_t (skills page) */
    int row;    /* 0 .. RG_UI_SHOP_ROWS-1 */
    bool holding;
    int hold_column;
    int hold_row;
    bool armor_modal;
    int armor_index; /* 0 .. RG_UI_SHOP_ARMOR_CHOICES-1 */
    int gear_row;    /* 0 .. RG_ARMOR_SLOT_COUNT-1 (gear page) */

    /*
     * Presentation stamps (ADR-0008): written on the update path by
     * `rg_ui_shop_note_move` / `rg_ui_shop_note_action` / `rg_ui_shop_animate`
     * and only read by the renderer. Never gameplay, never the output card.
     */
    uint64_t move_frame;    /* frame the cursor last moved (RG_FX_NEVER before) */
    int move_dir;           /* +1 right/down, -1 left/up, for the cursor's lean */
    uint64_t action_frame;  /* frame the last accepted command ran (RG_FX_NEVER) */
    int action_kind;        /* rg_ui_shop_command_kind_t of that command */
    int action_row;         /* row the command touched (src_row), or -1 */
    int action_dst_row;     /* second row it touched (dst_row), or -1 */
    int action_column;      /* column the cursor was on when it fired */
    int shown_skill_points; /* eased SP read-out; converges on the real purse */
    bool details;           /* SHIFT held: the tooltip's full scaling formula */
    int trait_index;        /* index in the visible traits list (HERO tab) */
    int trait_count;        /* number of traits shown */
} rg_ui_shop_t;

void rg_ui_shop_init(rg_ui_shop_t *state);

/*
 * Presentation stamps (ADR-0008). The platform snapshots the cursor with
 * `rg_ui_shop_cursor` before handling an action, then reports the movement and
 * the command it produced; `rg_ui_shop_animate` is called once per frame to
 * tick the eased SP read-out towards the real purse. Pure, deterministic, and
 * never read by `src/gameplay` or the output card.
 */
rg_ui_shop_cursor_t rg_ui_shop_cursor(const rg_ui_shop_t *state);
void rg_ui_shop_note_move(rg_ui_shop_t *state, rg_ui_shop_cursor_t before, uint64_t frame);
void rg_ui_shop_note_action(rg_ui_shop_t *state, rg_ui_shop_command_t command, uint64_t frame);
void rg_ui_shop_animate(rg_ui_shop_t *state, const rg_skill_shop_t *shop, uint64_t frame);

/* The skill in (column, row), or NULL when the slot is empty, locked or out of
 * range. */
const rg_skill_def_t *rg_ui_shop_slot_skill(const rg_skill_shop_t *shop, const rg_player_t *player,
                                            int column, int row);

/* Applies one action, returning the gameplay command it implies (NONE when the
 * action only moves the cursor, changes the held slot or flips the page).
 * NEXT_PANEL / PREV_PANEL switch between the skills and gear pages; on the gear
 * page only the gear cursor moves and FIGHT is still honoured. */
rg_ui_shop_command_t rg_ui_shop_handle(rg_ui_shop_t *state, rg_ui_action_t action,
                                       const rg_skill_shop_t *shop, const rg_player_t *player);

/* Opens / closes the armour reward modal (the platform triggers this after a
 * merge, and after the choice is equipped). */
void rg_ui_shop_open_armor_modal(rg_ui_shop_t *state);
void rg_ui_shop_close_armor_modal(rg_ui_shop_t *state);

/* Short three-character tag for an equipment slot: "HLM", "CHS", "LEG", "BOT",
 * "W1" or "W2". */
const char *rg_ui_shop_slot_abbrev(rg_armor_slot_t slot);

/* Formats an "equipped" line for the shop, e.g. "HLM Iron helm" or "W2 -" when
 * `item` is NULL. snprintf-like: writes a NUL-terminated string when `size > 0`
 * and returns the full length. */
int rg_ui_shop_format_equip(char *buf, int size, rg_armor_slot_t slot, const rg_armor_t *item);

int rg_ui_shop_build_trait_list(const rg_player_t *player, int *out_ids, int max_count);

#endif /* RG_UI_SHOP_H */
