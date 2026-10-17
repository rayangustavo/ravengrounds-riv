#ifndef RG_UI_H
#define RG_UI_H

#include <stdbool.h>

/*
 * Shared presentation types.
 *
 * This header is pure C99 and must never include <riv.h>: the screens' state,
 * navigation and layout logic are exercised by the native test suite (see
 * tests/test_ui_*.c). Only the renderer (`rg_ui_draw`) and `src/riv` talk to
 * libriv, which is what keeps the layer boundary from docs/architecture.md.
 */

/* The fixed reference resolution the UI is authored against (see ADR-0003). */
#define RG_UI_SCREEN_WIDTH 240
#define RG_UI_SCREEN_HEIGHT 136

/*
 * Abstract player actions, decoded from platform keys by `src/riv`. Keeping the
 * screens free of RIV keycodes is what makes them testable on any host.
 */
typedef enum {
    RG_UI_ACTION_NONE = 0,
    RG_UI_ACTION_UP,
    RG_UI_ACTION_DOWN,
    RG_UI_ACTION_LEFT,
    RG_UI_ACTION_RIGHT,
    RG_UI_ACTION_CONFIRM,    /* Enter / Space / gamepad A */
    RG_UI_ACTION_CANCEL,     /* Esc / Backspace / gamepad B */
    RG_UI_ACTION_NEXT_PANEL, /* Tab / E: cycle focus forward */
    RG_UI_ACTION_PREV_PANEL, /* Shift+Tab / Q: cycle focus back */
    RG_UI_ACTION_SELL        /* X / Delete: the shop's sell shortcut */
} rg_ui_action_t;

/* Top-level screens, mirroring the original `GamePhase` plus an end screen. */
typedef enum {
    RG_UI_SCREEN_MENU = 0,
    RG_UI_SCREEN_RACE_SELECT,
    RG_UI_SCREEN_SHOP,
    RG_UI_SCREEN_BATTLE,
    RG_UI_SCREEN_CLASS_DRAFT,
    RG_UI_SCREEN_GAME_OVER,
    RG_UI_SCREEN_COUNT
} rg_ui_screen_t;

/*
 * Semantic colours. The screens reason in roles, not palette indices, so the
 * palette can be re-quantised later without touching layout code (ADR-0003);
 * the renderer maps these to the active RIV palette.
 */
typedef enum {
    RG_UI_COLOR_BG = 0,
    RG_UI_COLOR_PANEL,
    RG_UI_COLOR_BORDER,
    RG_UI_COLOR_TEXT,
    RG_UI_COLOR_TEXT_DIM,
    RG_UI_COLOR_HIGHLIGHT,
    RG_UI_COLOR_GOLD,
    RG_UI_COLOR_HP,
    RG_UI_COLOR_MP,
    RG_UI_COLOR_DANGER
} rg_ui_color_t;

#endif /* RG_UI_H */
