#ifndef RG_UI_MENU_H
#define RG_UI_MENU_H

#include <stdint.h>

#include "ui/rg_ui.h"

/*
 * The title screen. Its only behaviour is a deterministic blinking prompt and
 * "any input starts the game", mirroring the original `menu.gd`.
 */

/* Frames per blink half-period: the original toggles at 4 Hz, i.e. every 15
 * frames at the 60 FPS target. */
#define RG_UI_MENU_BLINK_FRAMES 15

typedef struct {
    uint64_t start_frame; /* Frame the menu became active. */
} rg_ui_menu_t;

void rg_ui_menu_init(rg_ui_menu_t *menu, uint64_t frame);

/* True while the prompt is bright. A pure function of the frame counter, so it
 * stays reproducible in a replay. */
bool rg_ui_menu_prompt_on(const rg_ui_menu_t *menu, uint64_t frame);

/* The original starts on any key: any action other than NONE leaves the menu. */
bool rg_ui_menu_handle(rg_ui_menu_t *menu, rg_ui_action_t action);

#endif /* RG_UI_MENU_H */
