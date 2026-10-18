#include "ui/rg_ui_draw.h"

#include <riv.h>

#include <stdio.h>
#include <string.h>

#include "core/rg_version.h"
#include "ui/rg_ui.h"
#include "ui/rg_ui_text.h"

/*
 * Renderer only: no game logic belongs here (ADR-0007). It maps the kernel's
 * semantic colour roles to the active RIV palette and lays the screens out at
 * the fixed 240x136 reference resolution.
 *
 * The default RIV palette's names do not describe their RGB values (e.g.
 * RIV_COLOR_GOLD is a blue), so the roles are chosen by the colour they
 * actually render as, with a dark-fantasy bias.
 */
static uint32_t rg_ui_color(rg_ui_color_t role) {
    switch (role) {
    case RG_UI_COLOR_BG:
        return RIV_COLOR_DARKSLATE; /* dark maroon */
    case RG_UI_COLOR_PANEL:
        return RIV_COLOR_DARKERBROWN; /* near-black navy */
    case RG_UI_COLOR_BORDER:
        return RIV_COLOR_SLATE; /* muted brown */
    case RG_UI_COLOR_TEXT:
        return RIV_COLOR_LIGHTGREY; /* bone */
    case RG_UI_COLOR_TEXT_DIM:
        return RIV_COLOR_GREY; /* muted grey */
    case RG_UI_COLOR_HIGHLIGHT:
        return RIV_COLOR_LIGHTTEAL; /* bright yellow */
    case RG_UI_COLOR_GOLD:
        return RIV_COLOR_ORANGE; /* amber */
    case RG_UI_COLOR_HP:
        return RIV_COLOR_GREEN;
    case RG_UI_COLOR_MP:
        return RIV_COLOR_PEACH; /* blue */
    case RG_UI_COLOR_DANGER:
        return RIV_COLOR_RED;
    default:
        return RIV_COLOR_WHITE;
    }
}

#define RG_UI_DRAW_FONT3X5_ADVANCE 4

void rg_ui_draw_clear(void) { riv_clear(rg_ui_color(RG_UI_COLOR_BG)); }

void rg_ui_draw_menu(const rg_ui_menu_t *menu, uint64_t frame) {
    rg_ui_draw_clear();

    riv_draw_text("RAVENGROUNDS", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 36,
                  3, rg_ui_color(RG_UI_COLOR_GOLD));

    riv_draw_text("riv port", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 66, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    if (rg_ui_menu_prompt_on(menu, frame)) {
        riv_draw_text("PRESS ANY KEY", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                      RG_UI_SCREEN_HEIGHT - 28, 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    riv_draw_text(riv_tprintf("v%s", rg_version_string()), RIV_SPRITESHEET_FONT_3X5,
                  RIV_BOTTOMRIGHT, RG_UI_SCREEN_WIDTH - 2, RG_UI_SCREEN_HEIGHT - 2, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/* Draws wrapped text into a box, returning the y after the last line. */
static int rg_ui_draw_wrapped(const char *text, int x, int y, int max_cols, int max_y,
                              uint32_t color) {
    char line[64];
    int offset = 0;

    while (y + 5 <= max_y &&
           rg_ui_text_next_line(text, &offset, max_cols, line, (int)sizeof(line)) > 0) {
        riv_draw_text(line, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x, y, 1, color);
        y += 8;
    }
    return y;
}

void rg_ui_draw_race_select(const rg_ui_race_select_t *state) {
    const rg_race_def_t *race;
    int count = rg_ui_race_select_count();
    int i;

    rg_ui_draw_clear();

    riv_draw_text("CHOOSE YOUR RACE", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  4, 1, rg_ui_color(RG_UI_COLOR_GOLD));

    /* Left list of races. */
    for (i = 0; i < count; i++) {
        const rg_race_def_t *entry = rg_race_get_by_index(i);
        bool selected = (i == state->selected_index);
        int y = 24 + i * 12;

        if (selected) {
            riv_draw_rect_fill(4, y - 2, 90, 11, rg_ui_color(RG_UI_COLOR_PANEL));
            riv_draw_text(">", RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, 7, y, 1,
                          rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        }
        riv_draw_text(entry->display_name, RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, 16, y, 1,
                      selected ? rg_ui_color(RG_UI_COLOR_HIGHLIGHT)
                               : rg_ui_color(RG_UI_COLOR_TEXT));
    }

    /* Detail / lore card. */
    {
        const int px = 100;
        const int py = 18;
        const int pw = 132;
        const int ph = 112;
        const int inner_x = px + 6;
        const int max_cols = (pw - 12) / RG_UI_DRAW_FONT3X5_ADVANCE;
        uint32_t border =
            rg_ui_color(state->modal_open ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER);
        int y;

        riv_draw_rect_fill(px, py, pw, ph, rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(px, py, pw, ph, border);

        race = rg_ui_race_select_current(state);
        if (race) {
            riv_draw_text(race->display_name, RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, inner_x,
                          py + 6, 1, rg_ui_color(RG_UI_COLOR_GOLD));
            riv_draw_text(race->title, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, inner_x, py + 18, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT_DIM));

            y = py + 32;
            if (state->modal_open) {
                rg_ui_draw_wrapped(race->lore, inner_x, y, max_cols, py + ph - 6,
                                   rg_ui_color(RG_UI_COLOR_TEXT));
            } else {
                riv_draw_text("TRAITS", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, inner_x, y, 1,
                              rg_ui_color(RG_UI_COLOR_TEXT_DIM));
                rg_ui_draw_wrapped(race->traits_summary, inner_x, y + 10, max_cols, py + ph - 6,
                                   rg_ui_color(RG_UI_COLOR_TEXT));
            }
        }
    }

    riv_draw_text(state->modal_open ? "ENTER: START   ESC: CLOSE" : "ENTER: INSPECT   ESC: BACK",
                  RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT - 8, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/* ---- Shop ------------------------------------------------------------- */

/*
 * At 240x136 the two shop columns and a readable skill description cannot all
 * fit on one screen, so the shop is two pages sharing a header: the skill
 * market (offers, rotation, and a full-width description band) and the gear
 * sheet. The layout maths lives here, not in the kernel, so the reference
 * resolution stays a presentation concern (ADR-0007).
 */
#define RG_UI_SHOP_ROW_H 14
#define RG_UI_SHOP_GEAR_COLS 14 /* max characters per equipment entry */
#define RG_UI_SHOP_HEADER_Y 3

/*
 * Skill icons are 16x16 cells of one sheet (assets/art/skills16.png), laid out
 * 8 columns wide to mirror the `art16_x`/`art16_y` coordinates in skills.csv.
 * The sheet is loaded lazily on first use so a missing file degrades to the
 * text labels instead of aborting the frame.
 */
#define RG_UI_SKILL_ICON_SIZE 16
#define RG_UI_SKILL_SHEET_COLS 8
static uint64_t s_skill_sheet;   /* 0 = not loaded yet */
static bool s_skill_sheet_tried; /* only attempt the load once */

static uint64_t rg_ui_skill_sheet(void) {
    if (!s_skill_sheet_tried) {
        s_skill_sheet_tried = true;
        s_skill_sheet = riv_make_spritesheet(riv_make_image("skills16.png", -1),
                                             RG_UI_SKILL_ICON_SIZE, RG_UI_SKILL_ICON_SIZE);
    }
    return s_skill_sheet;
}

/* Draws the 16x16 icon for `skill` at (x, y). No-op when the sheet is absent. */
static void rg_ui_draw_skill_icon(const rg_skill_def_t *skill, int x, int y) {
    uint64_t sheet = rg_ui_skill_sheet();
    uint32_t n;

    if (sheet == 0 || skill == NULL) {
        return;
    }
    /* art16_x/y are pixel offsets into the sheet; convert to a cell index. */
    n = (uint32_t)(skill->art16_x / RG_UI_SKILL_ICON_SIZE) +
        (uint32_t)(skill->art16_y / RG_UI_SKILL_ICON_SIZE) * RG_UI_SKILL_SHEET_COLS;
    riv_draw_sprite(n, sheet, x, y, 1, 1, 1, 1);
}

/* Shared vitals/progress header, drawn on both shop pages. */
static void rg_ui_draw_shop_header(const rg_game_run_t *run) {
    const rg_player_t *player = &run->player;
    char buf[64];

    rg_ui_text_ratio(buf, (int)sizeof(buf), player->stats.hp, player->stats.total_hp);
    riv_draw_text(riv_tprintf("HP %s", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 3,
                  RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_HP));
    rg_ui_text_ratio(buf, (int)sizeof(buf), player->stats.mp, player->stats.total_mp);
    riv_draw_text(riv_tprintf("MP %s", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 44,
                  RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_MP));
    riv_draw_text(
        riv_tprintf("WINS %d/%d  LIVES %d", run->rounds_won, run->target_wins, run->lives),
        RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 92, RG_UI_SHOP_HEADER_Y, 1,
        rg_ui_color(RG_UI_COLOR_TEXT));
    riv_draw_text(riv_tprintf("%s L%d", player->character_class_name, player->level),
                  RIV_SPRITESHEET_FONT_3X5, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 3,
                  RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_GOLD));
}

static void rg_ui_copy_trunc(char *dst, int dst_size, const char *src, int max_chars) {
    int i = 0;

    if (dst_size <= 0) {
        return;
    }
    while (i < max_chars && i < dst_size - 1 && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void rg_ui_draw_shop_row(const rg_ui_shop_t *state, const rg_game_run_t *run, int column,
                                int row, int x, int y, int w) {
    const rg_skill_def_t *skill = rg_ui_shop_slot_skill(&run->shop, &run->player, column, row);
    bool is_cursor = (state->column == column && state->row == row && !state->armor_modal);
    bool is_held = state->holding && state->hold_column == column && state->hold_row == row;
    char label[RG_SKILL_NAME_MAX];
    uint32_t name_color;

    if (is_cursor) {
        riv_draw_rect_fill(x, y - 2, w, RG_UI_SHOP_ROW_H - 1, rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(x, y - 2, w, RG_UI_SHOP_ROW_H - 1,
                           rg_ui_color(is_held ? RG_UI_COLOR_GOLD : RG_UI_COLOR_HIGHLIGHT));
        riv_draw_text(">", RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, x + 2, y, 1,
                      rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    if (skill == NULL) {
        bool unlocked = (column == RG_UI_SHOP_COLUMN_OFFERS)
                            ? rg_skill_shop_is_offer_slot_unlocked(&run->shop, row)
                            : rg_player_is_slot_unlocked(&run->player, row);

        riv_draw_text(unlocked ? "- empty -" : "locked", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT,
                      x + 12, y + 3, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    name_color = is_cursor ? rg_ui_color(RG_UI_COLOR_HIGHLIGHT) : rg_ui_color(RG_UI_COLOR_TEXT);
    if (is_held) {
        name_color = rg_ui_color(RG_UI_COLOR_GOLD);
    }

    rg_ui_copy_trunc(label, (int)sizeof(label), skill->display_name, (w - 26) / 6);
    riv_draw_text(label, RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, x + 12, y, 1, name_color);

    if (column == RG_UI_SHOP_COLUMN_OFFERS && run->shop.config != NULL) {
        riv_draw_text(riv_tprintf("%d SP", run->shop.config->shop_buy_cost),
                      RIV_SPRITESHEET_FONT_3X5, RIV_TOPRIGHT, x + w - 4, y + 3, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

static void rg_ui_draw_shop_column(const rg_ui_shop_t *state, const rg_game_run_t *run, int column,
                                   int x, int y, int w, int h, const char *title,
                                   const char *title_right) {
    int i;

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, h, rg_ui_color(RG_UI_COLOR_BORDER));

    riv_draw_text(title, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 4, y + 4, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    if (title_right != NULL) {
        riv_draw_text(title_right, RIV_SPRITESHEET_FONT_3X5, RIV_TOPRIGHT, x + w - 4, y + 4, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT));
    }

    for (i = 0; i < RG_UI_SHOP_ROWS; i++) {
        rg_ui_draw_shop_row(state, run, column, i, x + 4, y + 16 + i * RG_UI_SHOP_ROW_H, w - 8);
    }
}

static void rg_ui_draw_armor_card(const rg_ui_shop_t *state, const rg_armor_t *armor, int index,
                                  int x, int y, int w, int h) {
    bool selected = (state->armor_index == index);
    char buf[16];

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, h,
                       rg_ui_color(selected ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER));
    if (selected) {
        riv_draw_rect_line(x + 1, y + 1, w - 2, h - 2, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    riv_draw_text(armor->display_name, RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, x + w / 2, y + 5, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));

    rg_ui_text_fx(buf, (int)sizeof(buf), armor->total_hp, 0);
    riv_draw_text(riv_tprintf("+%s HP", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 5, y + 16,
                  1, rg_ui_color(RG_UI_COLOR_HP));
    rg_ui_text_fx(buf, (int)sizeof(buf), armor->total_physical_power, 0);
    riv_draw_text(riv_tprintf("+%s ATK", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 5, y + 25,
                  1, rg_ui_color(RG_UI_COLOR_TEXT));
    rg_ui_text_fx(buf, (int)sizeof(buf), armor->total_armor, 0);
    riv_draw_text(riv_tprintf("+%s DEF", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 5, y + 34,
                  1, rg_ui_color(RG_UI_COLOR_TEXT));
    rg_ui_text_fx(buf, (int)sizeof(buf), armor->total_speed, 0);
    riv_draw_text(riv_tprintf("+%s SPD", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 5, y + 43,
                  1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

static void rg_ui_draw_shop_armor_modal(const rg_ui_shop_t *state, const rg_game_run_t *run) {
    const int px = 20;
    const int py = 24;
    const int pw = 200;
    const int ph = 88;
    int i;

    /* A modal over the shop panels: an opaque backdrop plus a bright frame. */
    riv_draw_rect_fill(px, py, pw, ph, rg_ui_color(RG_UI_COLOR_BG));
    riv_draw_rect_line(px, py, pw, ph, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    riv_draw_text("CHOOSE A REWARD", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  py + 5, 1, rg_ui_color(RG_UI_COLOR_GOLD));

    for (i = 0; i < RG_UI_SHOP_ARMOR_CHOICES && i < run->armor_choice_count; i++) {
        rg_ui_draw_armor_card(state, &run->armor_choices[i], i, px + 6 + i * 64, py + 18, 60, 56);
    }
    if (run->armor_choice_count <= 0) {
        riv_draw_text("NO REWARD AVAILABLE", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                      RG_UI_SCREEN_WIDTH / 2, py + 40, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    riv_draw_text(run->armor_choice_count > 0 ? "Z / ENTER CHOOSE" : "ENTER: CLOSE",
                  RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT - 8, 1, rg_ui_color(RG_UI_COLOR_TEXT));
}

/* Draw a single 16x16 icon slot with cursor/highlight for the given (column,row). */
static void rg_ui_draw_skill_icon_slot(const rg_ui_shop_t *state, const rg_skill_def_t *skill,
                                       int column, int row, int x, int y) {
    bool is_cursor = (state->column == column && state->row == row && !state->armor_modal);
    bool is_held = state->holding && state->hold_column == column && state->hold_row == row;
    uint32_t color = is_cursor ? rg_ui_color(is_held ? RG_UI_COLOR_GOLD : RG_UI_COLOR_HIGHLIGHT)
                               : rg_ui_color(RG_UI_COLOR_BORDER);

    /* Background panel. */
    riv_draw_rect_fill(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                       rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2, color);

    if (skill != NULL) {
        rg_ui_draw_skill_icon(skill, x, y);
    } else {
        riv_draw_rect_fill(x + RG_UI_SKILL_ICON_SIZE / 2 - 2, y + RG_UI_SKILL_ICON_SIZE / 2 - 2, 4,
                           4, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

/* The skill market page: SHOP and ROTATION as horizontal icon rows, stacked,
 * with the cursor's full description in the band below. */
static void rg_ui_draw_shop_skills(const rg_ui_shop_t *state, const rg_game_run_t *run) {
    const rg_skill_def_t *cursor_skill;
    char buf[64];
    int icon_x = 6;
    int icon_y_offers = 14;
    int icon_y_build = 14 + RG_UI_SKILL_ICON_SIZE + 10;
    int desc_y = 14 + 2 * (RG_UI_SKILL_ICON_SIZE + 10) + 4;
    int i;
    int cols = RG_UI_SHOP_ROWS; /* 5 */

    /* SHOP row label + icons. */
    riv_draw_text("SHOP", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 3, 7, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    for (i = 0; i < cols; i++) {
        const rg_skill_def_t *skill =
            rg_ui_shop_slot_skill(&run->shop, &run->player, RG_UI_SHOP_COLUMN_OFFERS, i);
        rg_ui_draw_skill_icon_slot(state, skill, RG_UI_SHOP_COLUMN_OFFERS, i,
                                   icon_x + i * (RG_UI_SKILL_ICON_SIZE + 4), icon_y_offers);
    }

    /* ROTATION row label + icons. */
    riv_draw_text("ROTATION", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 3,
                  7 + (RG_UI_SKILL_ICON_SIZE + 10), 1, rg_ui_color(RG_UI_COLOR_GOLD));
    for (i = 0; i < cols; i++) {
        const rg_skill_def_t *skill =
            rg_ui_shop_slot_skill(&run->shop, &run->player, RG_UI_SHOP_COLUMN_BUILD, i);
        rg_ui_draw_skill_icon_slot(state, skill, RG_UI_SHOP_COLUMN_BUILD, i,
                                   icon_x + i * (RG_UI_SKILL_ICON_SIZE + 4), icon_y_build);
    }

    /* Full-width description of whatever the cursor is on. */
    cursor_skill = rg_ui_shop_slot_skill(&run->shop, &run->player, state->column, state->row);
    riv_draw_rect_fill(2, desc_y, RG_UI_SCREEN_WIDTH - 4, 30, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(2, desc_y, RG_UI_SCREEN_WIDTH - 4, 30, rg_ui_color(RG_UI_COLOR_BORDER));
    if (cursor_skill != NULL) {
        if (state->column == RG_UI_SHOP_COLUMN_OFFERS && run->shop.config != NULL) {
            riv_snprintf(buf, sizeof(buf), "%s  -  %d SP", cursor_skill->display_name,
                         run->shop.config->shop_buy_cost);
        } else {
            riv_snprintf(buf, sizeof(buf), "%s", cursor_skill->display_name);
        }
        riv_draw_text(buf, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 6, desc_y + 3, 1,
                      rg_ui_color(RG_UI_COLOR_HIGHLIGHT));

        {
            char full[192];
            size_t flen = 0;
            full[0] = '\0';
            flen = (size_t)snprintf(full, sizeof(full), "%s", cursor_skill->description);
            if (cursor_skill->effect_count > 0 && flen < sizeof(full)-4) {
                int k;
                full[flen++] = ' ';
                full[flen++] = ' '; full[flen++] = '-'; full[flen++] = ' '; full[flen] = '\0';
                for (k = 0; k < cursor_skill->effect_count && flen < sizeof(full)-32; k++) {
                    const rg_skill_effect_t *e = &cursor_skill->effects[k];
                    int wrote;
                    if (k > 0 && flen < sizeof(full)-8) {
                        full[flen++] = ' '; full[flen++] = '/'; full[flen++] = ' ';
                        full[flen] = '\0';
                    }
                    if (e->target_self) {
                        wrote = snprintf(full + flen, sizeof(full) - flen, "+%.0f %s",
                                         e->amount, e->effect_type);
                    } else {
                        wrote = snprintf(full + flen, sizeof(full) - flen, "%s %.0f tgt",
                                         e->effect_type, e->amount);
                    }
                    if (wrote < 0) break;
                    flen += (size_t)wrote;
                }
            }
            rg_ui_draw_wrapped(full, 6, desc_y + 12, RG_UI_SHOP_GEAR_COLS * 4,
                               desc_y + 28, rg_ui_color(RG_UI_COLOR_TEXT));
        }
    } else {
        bool locked = (state->column == RG_UI_SHOP_COLUMN_OFFERS)
                          ? !rg_skill_shop_is_offer_slot_unlocked(&run->shop, state->row)
                          : !rg_player_is_slot_unlocked(&run->player, state->row);

        riv_draw_text(locked ? "SLOT LOCKED" : "SLOT EMPTY", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT,
                      6, desc_y + 3, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    riv_draw_text("ARROWS move   Z pick/place   C sell   X refresh   ENTER fight",
                  RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT - 5, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    riv_draw_text("Q/E: GEAR", RIV_SPRITESHEET_FONT_3X5, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 3,
                  RG_UI_SCREEN_HEIGHT - 12, 1, rg_ui_color(RG_UI_COLOR_GOLD));
    if (run->shop.config != NULL) {
        riv_draw_text(riv_tprintf("%d SP", run->shop.skill_points), RIV_SPRITESHEET_FONT_3X5,
                      RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 3, 7, 1, rg_ui_color(RG_UI_COLOR_TEXT));
    }
}

/* One slot in the gear sheet's equipment list. */
static void rg_ui_draw_gear_row(const rg_ui_shop_t *state, const rg_player_t *player, int slot,
                                int x, int y, int w) {
    const rg_armor_opt_t *opt = &player->equipment[slot];
    bool is_cursor = (state->gear_row == slot && !state->armor_modal);
    char line[48];

    if (is_cursor) {
        riv_draw_rect_fill(x, y - 2, w, RG_UI_SHOP_ROW_H - 1, rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(x, y - 2, w, RG_UI_SHOP_ROW_H - 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        riv_draw_text(">", RIV_SPRITESHEET_FONT_5X7, RIV_TOPLEFT, x + 2, y, 1,
                      rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    rg_ui_shop_format_equip(line, (int)sizeof(line), (rg_armor_slot_t)slot,
                            opt->present ? &opt->item : NULL);
    rg_ui_copy_trunc(line, (int)sizeof(line), line, (w - 14) / 4);
    riv_draw_text(line, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 12, y + 3, 1,
                  rg_ui_color(opt->present ? (is_cursor ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_TEXT)
                                           : RG_UI_COLOR_TEXT_DIM));
}

/* The full stat block of the gear cursor's item (or a hint when empty). */
static void rg_ui_draw_gear_detail(const rg_player_t *player, int slot, int x, int y, int w) {
    const rg_armor_opt_t *opt = &player->equipment[slot];
    char buf[24];

    if (!opt->present) {
        riv_draw_text("EMPTY SLOT", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, x + w / 2, y + 6, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        riv_draw_text("Nothing equipped here.", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, x + w / 2,
                      y + 20, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    riv_draw_text(opt->item.display_name, RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, x + w / 2, y + 2, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(rg_armor_slot_name((rg_armor_slot_t)slot), RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                  x + w / 2, y + 12, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    /* Two columns of stats. */
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_hp, 0);
    riv_draw_text(riv_tprintf("+%s HP", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 4, y + 24,
                  1, rg_ui_color(RG_UI_COLOR_HP));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_mp, 0);
    riv_draw_text(riv_tprintf("+%s MP", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 4, y + 33,
                  1, rg_ui_color(RG_UI_COLOR_MP));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_physical_power, 0);
    riv_draw_text(riv_tprintf("+%s ATK", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 4, y + 42,
                  1, rg_ui_color(RG_UI_COLOR_TEXT));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_magic_power, 0);
    riv_draw_text(riv_tprintf("+%s MAG", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 4, y + 51,
                  1, rg_ui_color(RG_UI_COLOR_TEXT));

    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_armor, 0);
    riv_draw_text(riv_tprintf("+%s DEF", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + w / 2,
                  y + 24, 1, rg_ui_color(RG_UI_COLOR_TEXT));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_magic_resistance, 0);
    riv_draw_text(riv_tprintf("+%s RES", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + w / 2,
                  y + 33, 1, rg_ui_color(RG_UI_COLOR_TEXT));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.total_speed, 0);
    riv_draw_text(riv_tprintf("+%s SPD", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + w / 2,
                  y + 42, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    rg_ui_text_fx(buf, (int)sizeof(buf), opt->item.critical_chance, 0);
    riv_draw_text(riv_tprintf("+%s CRT", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + w / 2,
                  y + 51, 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
}

/* The gear sheet page: a list of the six equipment slots plus the selected
 * item's full stat block. Read-only. */
static void rg_ui_draw_shop_gear(const rg_ui_shop_t *state, const rg_game_run_t *run) {
    const rg_player_t *player = &run->player;
    int panel_y = 15;
    int i;

    /* Left: the six equipment slots. */
    riv_draw_rect_fill(3, panel_y, 115, 96, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(3, panel_y, 115, 96, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text("EQUIPPED", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 7, panel_y + 4, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    for (i = 0; i < RG_PLAYER_EQUIPMENT_SLOTS; i++) {
        rg_ui_draw_gear_row(state, player, i, 7, panel_y + 16 + i * RG_UI_SHOP_ROW_H, 107);
    }

    /* Right: the selected slot's stats. */
    riv_draw_rect_fill(122, panel_y, 115, 96, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(122, panel_y, 115, 96, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text("DETAIL", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 126, panel_y + 4, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    rg_ui_draw_gear_detail(player, state->gear_row, 122, panel_y + 12, 115);

    riv_draw_text("ARROWS choose slot", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT - 5, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    riv_draw_text("Q/E: SHOP", RIV_SPRITESHEET_FONT_3X5, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 3,
                  RG_UI_SCREEN_HEIGHT - 12, 1, rg_ui_color(RG_UI_COLOR_GOLD));
}

void rg_ui_draw_shop(const rg_ui_shop_t *state, const rg_game_run_t *run) {
    rg_ui_draw_clear();
    rg_ui_draw_shop_header(run);

    if (state->page == RG_UI_SHOP_PAGE_GEAR) {
        rg_ui_draw_shop_gear(state, run);
    } else {
        rg_ui_draw_shop_skills(state, run);
    }

    if (state->armor_modal) {
        rg_ui_draw_shop_armor_modal(state, run);
    }
}

#define RG_UI_BATTLE_COL_W 112
#define RG_UI_BATTLE_ROW_H 9
#define RG_UI_BATTLE_ROW_GAP 1
#define RG_UI_BATTLE_LOG_Y 104
#define RG_UI_BATTLE_LOG_LINE_H 6
#define RG_UI_BATTLE_LOG_LINES 3

/* A filled gauge with its label drawn on top. */
static void rg_ui_draw_battle_bar(int x, int y, int w, int h, rg_fx_t current, rg_fx_t maximum,
                                  rg_ui_color_t fill, const char *label) {
    int filled = 0;

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    if (maximum > 0) {
        filled = (int)((int64_t)w * current / maximum);
        if (filled < 0) {
            filled = 0;
        } else if (filled > w) {
            filled = w;
        }
    }
    if (filled > 0) {
        riv_draw_rect_fill(x, y, filled, h, rg_ui_color(fill));
    }
    riv_draw_rect_line(x, y, w, h, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text(label, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 3, y + 2, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT));
}

/* One rotation slot: index, skill name and, when it acts next, a highlight. */
static void rg_ui_draw_battle_slot(int x, int y, int w, int index, const rg_skill_def_t *skill,
                                   bool is_next) {
    char label[RG_SKILL_NAME_MAX];

    riv_draw_rect_fill(x, y, w, RG_UI_BATTLE_ROW_H, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, RG_UI_BATTLE_ROW_H,
                       rg_ui_color(is_next ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER));

    riv_draw_text(riv_tprintf("%d", index + 1), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 3, y + 2,
                  1, rg_ui_color(is_next ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_TEXT_DIM));
    if (skill == NULL) {
        riv_draw_text("- empty -", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 12, y + 2, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    rg_ui_copy_trunc(label, (int)sizeof(label), skill->display_name, (w - 16) / 4);
    riv_draw_text(label, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x + 12, y + 2, 1,
                  rg_ui_color(is_next ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_TEXT));
}

/* Draws a combatant's column: identity, HP/MP and the full rotation. */
static void rg_ui_draw_battle_side(int x, int y, bool right, const char *name, int level,
                                   const rg_stats_t *stats, const rg_skill_def_t *const *build,
                                   int unlocked, int next_index, rg_ui_color_t accent) {
    char buf[48];
    int i;

    riv_draw_text(name, RIV_SPRITESHEET_FONT_5X7, right ? RIV_TOPRIGHT : RIV_TOPLEFT,
                  right ? x + RG_UI_BATTLE_COL_W : x, y, 1, rg_ui_color(accent));
    riv_draw_text(riv_tprintf("LV %d", level), RIV_SPRITESHEET_FONT_3X5,
                  right ? RIV_TOPRIGHT : RIV_TOPLEFT, right ? x + RG_UI_BATTLE_COL_W : x, y + 10, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    rg_ui_text_ratio(buf, (int)sizeof(buf), stats->hp, stats->total_hp);
    rg_ui_draw_battle_bar(x, y + 17, RG_UI_BATTLE_COL_W, 8, stats->hp, stats->total_hp,
                          RG_UI_COLOR_HP, riv_tprintf("HP %s", buf));
    rg_ui_text_ratio(buf, (int)sizeof(buf), stats->mp, stats->total_mp);
    rg_ui_draw_battle_bar(x, y + 27, RG_UI_BATTLE_COL_W, 8, stats->mp, stats->total_mp,
                          RG_UI_COLOR_MP, riv_tprintf("MP %s", buf));

    riv_draw_text("ROTATION", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x, y + 40, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    for (i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        const rg_skill_def_t *skill = (i < unlocked) ? build[i] : NULL;

        rg_ui_draw_battle_slot(x, y + 47 + i * (RG_UI_BATTLE_ROW_H + RG_UI_BATTLE_ROW_GAP),
                               RG_UI_BATTLE_COL_W, i, skill, i < unlocked && i == next_index);
    }
}

/* Per-hit read-out of the last resolved turn: one line per damage event, most
 * recent last. Nothing is drawn until a turn has resolved. */
static void rg_ui_draw_battle_log(const rg_turn_result_t *result, bool has_result) {
    char buf[48];
    int shown;
    int first;
    int ly = RG_UI_BATTLE_LOG_Y;
    int i;

    if (!has_result) {
        return;
    }
    if (result->damage_event_count <= 0) {
        riv_draw_text("NO DAMAGE THIS TURN", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 4, ly, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    shown = result->damage_event_count;
    if (shown > RG_UI_BATTLE_LOG_LINES) {
        shown = RG_UI_BATTLE_LOG_LINES;
    }
    first = result->damage_event_count - shown;
    for (i = 0; i < shown; i++) {
        const rg_damage_event_t *event = &result->damage_events[first + i];
        bool on_enemy = strcmp(event->target, "enemy") == 0;

        rg_ui_battle_format_event(buf, (int)sizeof(buf), event);
        riv_draw_text(buf, RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, 4, ly, 1,
                      rg_ui_color(on_enemy ? RG_UI_COLOR_HP : RG_UI_COLOR_DANGER));
        ly += RG_UI_BATTLE_LOG_LINE_H;
    }
}

void rg_ui_draw_battle(const rg_ui_battle_t *state, const rg_game_run_t *run,
                       const rg_battle_t *battle) {
    int p_next = 0;
    int e_next = 0;
    int p_total = 0;
    int e_total = 0;
    bool over = state->overlay_open || (battle != NULL && rg_battle_is_over(battle));

    rg_ui_draw_clear();

    if (battle != NULL) {
        p_total = rg_battle_player_rotation_size(battle);
        e_total = rg_battle_enemy_rotation_size(battle);
        p_next = rg_battle_player_next_slot_index(battle);
        e_next = rg_battle_enemy_next_slot_index(battle);
    }

    rg_ui_draw_battle_side(4, 4, false, run->player.character_class_name, run->player.level,
                           &run->player.stats, run->player.build, p_total, p_next,
                           RG_UI_COLOR_GOLD);
    rg_ui_draw_battle_side(124, 4, true, "ENEMY", run->enemy.level, &run->enemy.stats,
                           run->enemy.build, e_total, e_next, RG_UI_COLOR_DANGER);

    /* Vertical divider: stops above the per-hit log band. */
    riv_draw_rect_fill(119, 2, 1, RG_UI_BATTLE_LOG_Y - 4, rg_ui_color(RG_UI_COLOR_BORDER));

    /* Per-hit read-out of the last resolved turn. */
    rg_ui_draw_battle_log(&state->last_result, state->has_result);

    if (over) {
        const char *title =
            (battle != NULL && battle->outcome == RG_BATTLE_PLAYER_WON) ? "VICTORY" : "DEFEAT";
        rg_ui_color_t title_color = (battle != NULL && battle->outcome == RG_BATTLE_PLAYER_WON)
                                        ? RG_UI_COLOR_HP
                                        : RG_UI_COLOR_DANGER;
        int py = RG_UI_SCREEN_HEIGHT / 2 - 26;

        riv_draw_rect_fill(40, py, 160, 52, rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(40, py, 160, 52, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        riv_draw_text(title, RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, py + 10,
                      2, rg_ui_color(title_color));
        riv_draw_text(
            riv_tprintf("WINS %d/%d   LIVES %d", run->rounds_won, run->target_wins, run->lives),
            RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, py + 30, 1,
            rg_ui_color(RG_UI_COLOR_TEXT));
        riv_draw_text("ENTER: CONTINUE", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                      RG_UI_SCREEN_WIDTH / 2, py + 40, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    } else {
        riv_draw_text(
            riv_tprintf("TURN %d   ENTER: NEXT TURN", battle != NULL ? battle->turn_number + 1 : 1),
            RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT - 6,
            1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

/* Draws one "+= value label" line when the bonus is positive, returning the
 * next baseline y. Mirrors the original card's "+%.f HP" formatting. */
static int rg_ui_draw_class_bonus(int x, int y, const char *label, double value) {
    char buf[16];

    if (value <= 0.0) {
        return y;
    }
    rg_ui_text_fx(buf, (int)sizeof(buf), rg_fx_from_double(value), 0);
    riv_draw_text(riv_tprintf("+%s %s", buf, label), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, x, y, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT));
    return y + 8;
}

static void rg_ui_draw_class_card(const rg_ui_class_draft_t *state, const rg_game_run_t *run,
                                  int index, int x, int y, int w, int h) {
    const rg_class_def_t *cls;
    rg_stat_bonus_t bonus;
    bool selected = (index == state->selected);
    int class_id;
    int inner_x;
    int ly;
    int casts;

    if (index >= state->choice_count) {
        return;
    }
    class_id = state->choice_ids[index];
    cls = run->database != NULL ? rg_database_get_class(run->database, class_id) : NULL;
    if (cls == NULL) {
        return;
    }

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, h,
                       rg_ui_color(selected ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER));
    if (selected) {
        riv_draw_rect_line(x + 1, y + 1, w - 2, h - 2, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    inner_x = x + 5;
    riv_draw_text(cls->display_name, RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, x + w / 2, y + 6, 1,
                  rg_ui_color(selected ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_GOLD));

    bonus = rg_class_get_bonus_stats(class_id);
    ly = y + 20;
    ly = rg_ui_draw_class_bonus(inner_x, ly, "HP", bonus.hp);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "MP", bonus.mp);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "ATK", bonus.physical_power);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "MAG", bonus.magic_power);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "DEF", bonus.armor);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "RES", bonus.magic_resistance);
    ly = rg_ui_draw_class_bonus(inner_x, ly, "SPD", bonus.speed);
    if (bonus.critical_chance > 0.0) {
        char buf[16];

        rg_ui_text_fx(buf, (int)sizeof(buf), rg_fx_from_double(bonus.critical_chance), 0);
        riv_draw_text(riv_tprintf("+%s%% CRT", buf), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, inner_x,
                      ly, 1, rg_ui_color(RG_UI_COLOR_TEXT));
    }

    riv_draw_text("+20% EFFICACY", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, inner_x, y + h - 18, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));

    casts = rg_game_run_class_cast_count(run, class_id);
    if (casts > 0) {
        riv_draw_text(riv_tprintf("USED %dx", casts), RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT,
                      inner_x, y + h - 9, 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    } else {
        riv_draw_text("UNUSED", RIV_SPRITESHEET_FONT_3X5, RIV_TOPLEFT, inner_x, y + h - 9, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

void rg_ui_draw_class_draft(const rg_ui_class_draft_t *state, const rg_game_run_t *run) {
    bool first = (run->player.active_class_count == 0);
    int i;

    rg_ui_draw_clear();

    riv_draw_text(first ? "CHOOSE YOUR CLASS" : "CHOOSE YOUR SPECIALIZATION",
                  RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 5, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(first ? "Channel a vocation to survive the wilds."
                        : "Add a secondary archetype for hybrid synergy.",
                  RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 16, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    for (i = 0; i < RG_UI_CLASS_DRAFT_MAX; i++) {
        rg_ui_draw_class_card(state, run, i, 8 + i * 77, 24, 70, 100);
    }

    riv_draw_text("ARROWS choose   ENTER pick", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT - 6, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

void rg_ui_draw_game_over(const rg_game_run_t *run) {
    bool completed = rg_game_run_is_completed(run);

    rg_ui_draw_clear();

    riv_draw_text(completed ? "RUN COMPLETE" : "GAME OVER", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, 44, 3,
                  rg_ui_color(completed ? RG_UI_COLOR_HP : RG_UI_COLOR_DANGER));

    riv_draw_text(riv_tprintf("VICTORIES %d/%d", run->rounds_won, run->target_wins),
                  RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 78, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(riv_tprintf("LIVES REMAINING %d", run->lives), RIV_SPRITESHEET_FONT_3X5,
                  RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 92, 1, rg_ui_color(RG_UI_COLOR_TEXT));

    riv_draw_text("ENTER: MAIN MENU", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT - 12, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}
