#ifndef RG_UI_DRAW_H
#define RG_UI_DRAW_H

#include <stdint.h>

#include "gameplay/rg_battle.h"
#include "gameplay/rg_game_run.h"
#include "ui/rg_ui_battle.h"
#include "ui/rg_ui_class_draft.h"
#include "ui/rg_ui_menu.h"
#include "ui/rg_ui_options.h"
#include "ui/rg_ui_race_select.h"
#include "ui/rg_ui_shop.h"

/*
 * The libriv renderer. This is the only UI translation unit that includes
 * <riv.h>; it turns the pure kernel's state into draw calls and holds no game
 * logic (see ADR-0007). Screens are drawn through the `rg_ui_*` kernel types
 * only, so the header stays free of libriv.
 */

/* Clears the whole frame to the background colour. */
void rg_ui_draw_clear(void);

void rg_ui_draw_menu(const rg_ui_menu_t *menu, uint64_t frame);
void rg_ui_draw_race_select(const rg_ui_race_select_t *state, uint64_t frame);
void rg_ui_draw_shop(const rg_ui_shop_t *state, const rg_game_run_t *run, uint64_t frame);
void rg_ui_draw_battle(const rg_ui_battle_t *state, const rg_game_run_t *run,
                       const rg_battle_t *battle, uint64_t frame);
void rg_ui_draw_class_draft(const rg_ui_class_draft_t *state, const rg_game_run_t *run,
                            uint64_t frame);
void rg_ui_draw_game_over(const rg_game_run_t *run, uint64_t frame);
void rg_ui_draw_options(const rg_ui_options_t *opt, uint64_t frame);

static void rg_ui_draw_panel_frame(int x, int y, int w, int h, uint32_t border);

/*
 * The screen transition curtain (ADR-0008): two solid bands close over the
 * display and part again over `RG_UI_TRANSITION_FRAMES`, with a 1px gold lip
 * on each inner edge. Drawn last, over whichever screen was just entered.
 * `start` is the frame the screen became active; nothing is drawn once the
 * transition has run its course.
 */
void rg_ui_draw_transition(uint64_t start, uint64_t frame);

#endif /* RG_UI_DRAW_H */
