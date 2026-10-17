#include "ui/rg_ui_draw.h"

#include <riv.h>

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

void rg_ui_draw_placeholder(const char *title) {
    rg_ui_draw_clear();

    riv_draw_text(title, RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT / 2 - 10, 2, rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text("not implemented yet", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT / 2 + 8, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}
