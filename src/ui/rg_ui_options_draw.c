#include "ui/rg_ui_options.h"

#include <stdio.h>

#include <riv.h>

#include "ui/rg_ui.h"
#include "ui/rg_ui_draw.h"

#define OPT_FONT_BODY 0
#define OPT_FONT_HEAD 1
#define OPT_PAL_TEXT 13
#define OPT_PAL_DIM 11
#define OPT_PAL_HI 19

void rg_ui_options_draw(const rg_ui_options_t *opt, uint64_t frame) {
    int x = 8;
    int y = 6;
    int w = 224;
    int h = 124;
    int sy = y + 18;
    int i;
    (void)frame;

    /* backdrop already painted; draw framed panel like shop/other screens */
    extern void rg_ui_draw_panel_frame_ext(int x, int y, int w, int h, uint32_t border);
    /* use existing panel frame style */
    /* draw via draw helpers: call through drawing by reusing logic */
    /* panel */
    {
        /* shadow */
        riv_draw_rect_fill(x + 1, y + h, w - 1, 1, 2);
        riv_draw_rect_fill(x + w, y + 1, 1, h - 1, 2);
        riv_draw_rect_fill(x, y, w, h, 0x1c1626);
        riv_draw_rect_fill(x, y, w, 1, 16);
        if (w > 2 && h > 2) {
            riv_draw_rect_fill(x + 1, y + 1, w - 2, 1, 16);
            riv_draw_rect_fill(x + 1, y + h - 2, w - 2, 1, 2);
            riv_draw_rect_fill(x + 1, y + 2, 1, h - 4, 16);
            riv_draw_rect_fill(x + w - 2, y + 2, 1, h - 4, 2);
        }
    }

    /* Title */
    riv_draw_text("OPTIONS", OPT_FONT_HEAD, RIV_CENTER, 120, y + 6, 1, OPT_PAL_TEXT);
    /* subtle rule */
    riv_draw_rect_fill(x + 6, y + 16, w - 12, 1, 7);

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
            /* gold marker like UI */
            riv_draw_text(">", OPT_FONT_BODY, RIV_TOPLEFT, x + 6, iy - 1, 1, OPT_PAL_HI);
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 16, iy, 1, OPT_PAL_HI);
        } else {
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 16, iy, 1, OPT_PAL_DIM);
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
            riv_draw_text(buf, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 8, iy, 1, OPT_PAL_TEXT);
            /* bar */
            int bx = x + 92;
            int by = iy;
            int bw = 92;
            int bh = 2;
            riv_draw_rect_fill(bx, by + 2, bw, bh, 0x1c1626);
            riv_draw_rect_fill(bx, by + 1, bw, 1, 7);
            riv_draw_rect_fill(bx, by + 3, bw, 1, 2);
            int fw = (int)(bw * v + 0.5f);
            if (fw > bw) {
                fw = bw;
            }
            if (fw < 0) {
                fw = 0;
            }
            if (fw > 0) {
                riv_draw_rect_fill(bx, by + 2, fw, bh, OPT_PAL_HI);
            }
            /* handle */
            if (opt->selected == i && fw >= 0) {
                int hx = bx + fw;
                if (hx < bx) {
                    hx = bx;
                }
                if (hx > bx + bw - 1) {
                    hx = bx + bw - 1;
                }
                riv_draw_rect_fill(hx, by + 1, 1, 4, OPT_PAL_HI);
            }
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
            riv_draw_text(onoff, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 8, iy, 1,
                          b ? OPT_PAL_HI : OPT_PAL_DIM);
        }
        /* actions no value */
    }
}
