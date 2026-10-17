#include "tests/rg_test.h"
#include "ui/rg_ui_menu.h"

static void prompt_blinks_from_the_start_frame(void) {
    rg_ui_menu_t menu;

    rg_ui_menu_init(&menu, 0);
    RG_CHECK(rg_ui_menu_prompt_on(&menu, 0));
    RG_CHECK(rg_ui_menu_prompt_on(&menu, RG_UI_MENU_BLINK_FRAMES - 1));
    RG_CHECK(!rg_ui_menu_prompt_on(&menu, RG_UI_MENU_BLINK_FRAMES));
    RG_CHECK(!rg_ui_menu_prompt_on(&menu, 2 * RG_UI_MENU_BLINK_FRAMES - 1));
    RG_CHECK(rg_ui_menu_prompt_on(&menu, 2 * RG_UI_MENU_BLINK_FRAMES));

    /* The phase is relative to the menu's own start frame. */
    rg_ui_menu_init(&menu, 100);
    RG_CHECK(rg_ui_menu_prompt_on(&menu, 100));
    RG_CHECK(!rg_ui_menu_prompt_on(&menu, 100 + RG_UI_MENU_BLINK_FRAMES));

    /* A frame before the start is treated as the start (no underflow). */
    RG_CHECK(rg_ui_menu_prompt_on(&menu, 50));
}

static void any_action_starts_the_game(void) {
    rg_ui_menu_t menu;

    rg_ui_menu_init(&menu, 0);
    RG_CHECK(!rg_ui_menu_handle(&menu, RG_UI_ACTION_NONE));
    RG_CHECK(rg_ui_menu_handle(&menu, RG_UI_ACTION_CONFIRM));
    RG_CHECK(rg_ui_menu_handle(&menu, RG_UI_ACTION_CANCEL));
    RG_CHECK(rg_ui_menu_handle(&menu, RG_UI_ACTION_UP));
}

int main(void) {
    RG_RUN(prompt_blinks_from_the_start_frame);
    RG_RUN(any_action_starts_the_game);
    return rg_test_report();
}
