#include "ui/rg_ui_options.h"

#include <stdio.h>

#include <riv.h>

#include "ui/rg_ui_draw.h"

#define OPT_FONT_BODY 0
#define OPT_FONT_HEAD 1
#define OPT_PAL_SHADOW 2
#define OPT_PAL_TRIM 16

#define OPT_PAL_BG 0
#define OPT_PAL_PANEL 3
#define OPT_PAL_TEXT 13
#define OPT_PAL_DIM 11
#define OPT_PAL_HI 19
#define OPT_PAL_BAR 7

void rg_ui_options_draw(const rg_ui_options_t *opt, uint64_t frame) {
    int x = 8;
    int y = 8;
    int w = 224;
    int h = 120;
    int sy = y + 10;
    int i;
    (void)frame;

    riv_draw_rect_fill(0, 0, RG_UI_SCREEN_WIDTH, RG_UI_SCREEN_HEIGHT, rg_ui_color(RG_UI_COLOR_BG));
    /* simple panel frame */
    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_fill(x, y, w, 1, OPT_PAL_TRIM);
    riv_draw_rect_fill(x, y + h - 1, w, 1, OPT_PAL_SHADOW);
    riv_draw_rect_fill(x, y, 1, h, OPT_PAL_TRIM);
    riv_draw_rect_fill(x + w - 1, y, 1, h, OPT_PAL_SHADOW);

    /* Title */
    riv_draw_text("OPTIONS", OPT_FONT_HEAD, RIV_CENTER, 120, y + 4, 1, OPT_PAL_TEXT);

    /* Items */
    const char *labels[RG_OPT_COUNT] = {
        "Master",   "Music",          "SFX",          "Mute All",       "Screenshake",
        "UI Flash", "Damage Numbers", "CRT Vignette", "Reset Defaults", "Back",
    };

    for (i = 0; i < RG_OPT_COUNT; i++) {
        int iy = sy + i * 10;
        if (iy > y + h - 8) {
            break;
        }
        if (i == opt->selected) {
            riv_draw_text(">", OPT_FONT_BODY, RIV_TOPLEFT, x + 4, iy - 1, 1, OPT_PAL_HI);
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 12, iy, 1, OPT_PAL_HI);
        } else {
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 12, iy, 1, OPT_PAL_DIM);
        }

        /* Values */
        if (i <= RG_OPT_SFX) {
            float v = 0.0f;
            if (i == RG_OPT_MASTER) {
                v = opt->vol.master;
            } else if (i == RG_OPT_MUSIC) {
                v = opt->vol.music;
            } else if (i == RG_OPT_SFX) {
                v = opt->vol.sfx;
            }
            int pct = (int)(v * 100.0f + 0.5f);
            if (pct < 0) {
                pct = 0;
            }
            if (pct > 100) {
                pct = 100;
            }
            char buf[16];
            snprintf(buf, sizeof(buf), "%d%%", pct);
            riv_draw_text(buf, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 6, iy, 1, OPT_PAL_TEXT);
            /* simple bar */
            int bx = x + 90;
            int by = iy;
            int bw = 70;
            int bh = 2;
            riv_draw_rect_fill(bx, by + 2, bw, bh, rg_ui_color(RG_UI_COLOR_PANEL));
            int fw = (int)(bw * v + 0.5f);
            if (fw > bw) {
                fw = bw;
            }
            if (fw < 0) {
                fw = 0;
            }
            riv_draw_rect_fill(bx, by + 2, fw, bh, OPT_PAL_HI);
        } else if (i >= RG_OPT_MUTED && i <= RG_OPT_CRT_VIGNETTE) {
            const char *onoff = "OFF";
            bool b = false;
            if (i == RG_OPT_MUTED) {
                b = opt->vol.muted;
            } else if (i == RG_OPT_SCREENSHAKE) {
                b = opt->screenshake;
            } else if (i == RG_OPT_UI_FLASH) {
                b = opt->ui_flash;
            } else if (i == RG_OPT_DAMAGE_NUMBERS) {
                b = opt->damage_numbers;
            } else if (i == RG_OPT_CRT_VIGNETTE) {
                b = opt->crt_vignette;
            }
            if (b) {
                onoff = "ON";
            }
            riv_draw_text(onoff, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 6, iy, 1,
                          b ? OPT_PAL_HI : OPT_PAL_DIM);
        }
        /* actions no value */
    }
}
