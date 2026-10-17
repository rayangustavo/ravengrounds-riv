#include "ui/rg_ui_menu.h"

void rg_ui_menu_init(rg_ui_menu_t *menu, uint64_t frame) { menu->start_frame = frame; }

bool rg_ui_menu_prompt_on(const rg_ui_menu_t *menu, uint64_t frame) {
    uint64_t elapsed = (frame >= menu->start_frame) ? (frame - menu->start_frame) : 0;
    return ((elapsed / RG_UI_MENU_BLINK_FRAMES) % 2) == 0;
}

bool rg_ui_menu_handle(rg_ui_menu_t *menu, rg_ui_action_t action) {
    (void)menu;
    return action != RG_UI_ACTION_NONE;
}
