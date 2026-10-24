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
#define OPT_PAL_GOLD 18
#define OPT_PAL_BORDER 7
#define OPT_PAL_SHADOW 2
#define OPT_PAL_TRIM 16
#define OPT_PAL_PANEL 3

void rg_ui_options_draw(const rg_ui_options_t *opt, uint64_t frame) {
    int x = 6;
    int y = 4;
    int w = 228;
    int h = 128;
    int sy = y + 22;
    int i;
    (void)frame;

    /* panel with frame style */
    {
        riv_draw_rect_fill(x + 1, y + h, w - 1, 1, OPT_PAL_SHADOW);
        riv_draw_rect_fill(x + w, y + 1, 1, h - 1, OPT_PAL_SHADOW);
        riv_draw_rect_fill(x, y, w, h, 0x241d31);
        riv_draw_rect_fill(x, y, w, 1, OPT_PAL_TRIM);
        if (w > 2 && h > 2) {
            riv_draw_rect_fill(x + 1, y + 1, w - 2, 1, OPT_PAL_TRIM);
            riv_draw_rect_fill(x + 1, y + h - 2, w - 2, 1, OPT_PAL_SHADOW);
            riv_draw_rect_fill(x + 1, y + 2, 1, h - 4, OPT_PAL_TRIM);
            riv_draw_rect_fill(x + w - 2, y + 2, 1, h - 4, OPT_PAL_SHADOW);
        }
    }

    /* Title */
    riv_draw_text("OPTIONS", OPT_FONT_HEAD, RIV_CENTER, 120, y + 10, 1, OPT_PAL_GOLD);
    riv_draw_rect_fill(x + 10, y + 20, w - 20, 1, OPT_PAL_BORDER);

    /* Items */
    const char *labels[RG_OPT_COUNT] = {
        "Master Volume", "Music Volume",   "SFX Volume",   "Mute All",       "Screenshake",
        "UI Flash",      "Damage Numbers", "CRT Vignette", "Reset Defaults", "Back",
    };

    for (i = 0; i < RG_OPT_COUNT; i++) {
        int iy = sy + i * 10;
        if (iy > y + h - 4) {
            break;
        }
        if (i == opt->selected) {
            /* gold marker */
            riv_draw_rect_fill(x + 10, iy - 1, 2, 7, OPT_PAL_HI);
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 18, iy, 1, OPT_PAL_HI);
        } else {
            riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 18, iy, 1, OPT_PAL_TEXT);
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
            riv_draw_text(buf, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 12, iy, 1,
                          opt->selected == i ? OPT_PAL_HI : OPT_PAL_TEXT);
            /* bar */
            int bx = x + 104;
            int by = iy;
            int bw = 86;
            int bh = 2;
            riv_draw_rect_fill(bx, by + 2, bw, bh, 0x14101c);
            riv_draw_rect_fill(bx, by + 1, bw, 1, OPT_PAL_BORDER);
            riv_draw_rect_fill(bx, by + 3, bw, 1, OPT_PAL_SHADOW);
            int fw = (int)(bw * v + 0.5f);
            if (fw > bw) {
                fw = bw;
            }
            if (fw < 0) {
                fw = 0;
            }
            if (fw > 0) {
                riv_draw_rect_fill(bx, by + 2, fw, bh,
                                   opt->selected == i ? OPT_PAL_HI : OPT_PAL_GOLD);
            }
            if (opt->selected == i) {
                int hx = bx + fw;
                if (hx < bx) {
                    hx = bx;
                }
                if (hx > bx + bw - 1) {
                    hx = bx + bw - 1;
                }
                riv_draw_rect_fill(hx - 1, by + 1, 3, 4, OPT_PAL_HI);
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
            riv_draw_text(onoff, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 12, iy, 1,
                          (opt->selected == i) ? (b ? OPT_PAL_HI : OPT_PAL_GOLD)
                                               : (b ? OPT_PAL_TEXT : OPT_PAL_DIM));
        }
        /* actions no value */
    }
}
