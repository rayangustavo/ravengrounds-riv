#include "ui/rg_ui_options.h"

#include <stdio.h>

#include <riv.h>

#include "ui/rg_ui.h"
#include "ui/rg_ui_draw.h"
#include "ui/rg_ui_fx.h"

#define OPT_FONT_BODY 0
#define OPT_FONT_HEAD 1

/* Palette indices matching rg_ui_draw.c */
#define O_PAL_KEY 0
#define O_PAL_FONT 1
#define O_PAL_SHADOW 2
#define O_PAL_PANEL 3
#define O_PAL_BG 4
#define O_PAL_BORDER 7
#define O_PAL_TEXT_DIM 11
#define O_PAL_TEXT 13
#define O_PAL_GOLD 18
#define O_PAL_HIGHLIGHT 19

/*
 * Options menu (ESC). Drawn with the same chrome/palette as the rest of the UI
 * so labels stay legible against the dark frame.
 */
void rg_ui_draw_options(const rg_ui_options_t *opt, uint64_t frame) {
    int x = 10;
    int y = 10;
    int w = 220;
    int h = 116;
    int sy = y + 22;
    int i;
    int lean;
    bool action_on;

    /* Paint backdrop like other screens */
    riv_draw_rect_fill(0, 0, RG_UI_SCREEN_WIDTH, RG_UI_SCREEN_HEIGHT, O_PAL_BG);

    /* Panel with shadow + 2px trim */
    {
        riv_draw_rect_fill(x + 1, y + h, w - 1, 1, O_PAL_SHADOW);
        riv_draw_rect_fill(x + w, y + 1, 1, h - 1, O_PAL_SHADOW);
        riv_draw_rect_fill(x, y, w, h, O_PAL_PANEL);
        riv_draw_rect_fill(x, y, w, 1, 16);
        if (w > 2 && h > 2) {
            riv_draw_rect_fill(x + 1, y + 1, w - 2, 1, 16);
            riv_draw_rect_fill(x + 1, y + h - 2, w - 2, 1, O_PAL_SHADOW);
            riv_draw_rect_fill(x + 1, y + 2, 1, h - 4, 16);
            riv_draw_rect_fill(x + w - 2, y + 2, 1, h - 4, O_PAL_SHADOW);
        }
    }

    /* Title */
    riv_draw_text("OPTIONS", OPT_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, y + 8, 1,
                  O_PAL_GOLD);
    riv_draw_rect_fill(x + 10, y + 18, w - 20, 1, O_PAL_BORDER);

    /* Cursor animation */
    lean = 0;
    if (opt != NULL) {
        lean = rg_fx_ease_out(opt->move_frame, frame, 6, opt->move_dir, 0);
    }
    action_on = opt != NULL && rg_fx_running(opt->action_frame, frame, 8);

    /* Items */
    const char *labels[RG_OPT_COUNT] = {
        "Master",   "Music",          "SFX",          "Mute All",       "Screenshake",
        "UI Flash", "Damage Numbers", "CRT Vignette", "Reset Defaults", "Back",
    };

    for (i = 0; i < RG_OPT_COUNT; i++) {
        int iy = sy + i * 10;
        uint32_t label_col = O_PAL_TEXT;
        bool selected = opt != NULL && i == opt->selected;
        bool flashed = action_on && opt != NULL && opt->action_item == i;

        if (iy > y + h - 6) {
            break;
        }
        if (flashed) {
            riv_draw_rect_fill(x + 8, iy - 1, w - 16, 8, 16);
        }
        if (selected) {
            /* gold marker like other lists */
            riv_draw_text(">", OPT_FONT_BODY, RIV_TOPLEFT, x + 10 + lean, iy - 1, 1,
                          O_PAL_HIGHLIGHT);
            label_col = O_PAL_HIGHLIGHT;
        } else {
            label_col = O_PAL_TEXT;
        }
        riv_draw_text(labels[i], OPT_FONT_BODY, RIV_TOPLEFT, x + 18 + lean, iy, 1, label_col);

        /* Values */
        if (opt != NULL && i <= RG_OPT_SFX) {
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
            uint32_t val_col = selected ? O_PAL_HIGHLIGHT : O_PAL_TEXT;
            if (flashed) {
                val_col = O_PAL_HIGHLIGHT;
            }
            riv_draw_text(buf, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 10, iy, 1, val_col);
            /* bar */
            int bx = x + 110;
            int by = iy;
            int bw = 76;
            int bh = 2;
            riv_draw_rect_fill(bx, by + 2, bw, bh, O_PAL_SHADOW);
            riv_draw_rect_fill(bx, by + 1, bw, 1, O_PAL_BORDER);
            riv_draw_rect_fill(bx, by + 3, bw, 1, O_PAL_PANEL);
            int fw = (int)(bw * v + 0.5f);
            if (fw > bw) {
                fw = bw;
            }
            if (fw < 0) {
                fw = 0;
            }
            if (fw > 0) {
                uint32_t bar_col = selected ? O_PAL_HIGHLIGHT : O_PAL_GOLD;
                riv_draw_rect_fill(bx, by + 2, fw, bh, bar_col);
            }
            if (selected) {
                int hx = bx + fw;
                if (hx < bx) {
                    hx = bx;
                }
                if (hx > bx + bw - 1) {
                    hx = bx + bw - 1;
                }
                riv_draw_rect_fill(hx, by + 1, 1, 4, O_PAL_HIGHLIGHT);
            }
        } else if (opt != NULL && i >= RG_OPT_MUTED && i <= RG_OPT_CRT_VIGNETTE) {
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
            uint32_t oc = O_PAL_TEXT;
            if (b) {
                oc = O_PAL_GOLD;
            }
            if (selected) {
                oc = b ? O_PAL_HIGHLIGHT : O_PAL_GOLD;
            }
            if (flashed) {
                oc = b ? O_PAL_HIGHLIGHT : O_PAL_TEXT;
            }
            riv_draw_text(onoff, OPT_FONT_BODY, RIV_TOPRIGHT, x + w - 10, iy, 1, oc);
        }
        /* actions no value */
    }

    /* Footer hint */
    riv_draw_text("ARROWS ADJUST   ENTER SELECT   ESC BACK", OPT_FONT_BODY, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, y + h - 6, 1, O_PAL_TEXT);
}
