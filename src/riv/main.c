/*
 * RAVENGROUNDS - RIV cartridge entry point.
 *
 * Phase 0: renders a title screen and writes a minimal output card, proving
 * the toolchain and the platform contract end to end.
 *
 * This is the only layer allowed to talk to libriv directly alongside
 * `src/ui` (see docs/architecture.md).
 */

#include <riv.h>

#include "core/rg_version.h"

#define RG_SCREEN_WIDTH 240
#define RG_SCREEN_HEIGHT 136
#define RG_TARGET_FPS 60

/* Colour aliases so the palette can be swapped later (see ADR-0003). */
#define RG_COLOR_BG RIV_COLOR_DARKSLATE
#define RG_COLOR_TITLE RIV_COLOR_GOLD
#define RG_COLOR_SUBTITLE RIV_COLOR_LIGHTGREY
#define RG_COLOR_PROMPT_ON RIV_COLOR_WHITE
#define RG_COLOR_PROMPT_OFF RIV_COLOR_GREY

/*
 * Writes the canonical run result. See ADR-0004 for the schema contract.
 * Phase 0 emits a minimal card; run/build sections arrive in Phase 5.
 */
static void rg_write_outcard(void) {
    riv->outcard_len =
        riv_snprintf((char *)riv->outcard, RIV_SIZE_OUTCARD,
                     "JSON{\"game\":\"%s\",\"version\":\"%s\",\"phase\":0,\"frames\":%d}",
                     RG_GAME_NAME, rg_version_string(), (int)riv->frame);
}

static void rg_draw_title(long frame) {
    riv_clear(RG_COLOR_BG);

    riv_draw_text("RAVENGROUNDS", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_SCREEN_WIDTH / 2,
                  RG_SCREEN_HEIGHT / 2 - 20, 3, RG_COLOR_TITLE);

    riv_draw_text("riv port - phase 0", RIV_SPRITESHEET_FONT_3X5, RIV_CENTER, RG_SCREEN_WIDTH / 2,
                  RG_SCREEN_HEIGHT / 2 + 8, 1, RG_COLOR_SUBTITLE);

    /* Blink the prompt at a steady, deterministic rate. */
    uint32_t prompt_col = (frame % 60 < 30) ? RG_COLOR_PROMPT_ON : RG_COLOR_PROMPT_OFF;
    riv_draw_text("PRESS ANY KEY", RIV_SPRITESHEET_FONT_5X7, RIV_CENTER, RG_SCREEN_WIDTH / 2,
                  RG_SCREEN_HEIGHT - 24, 1, prompt_col);

    riv_draw_text(riv_tprintf("v%s", rg_version_string()), RIV_SPRITESHEET_FONT_3X5,
                  RIV_BOTTOMRIGHT, RG_SCREEN_WIDTH - 1, RG_SCREEN_HEIGHT - 1, 1, RG_COLOR_SUBTITLE);
}

int main(void) {
    riv->width = RG_SCREEN_WIDTH;
    riv->height = RG_SCREEN_HEIGHT;
    riv->target_fps = RG_TARGET_FPS;

    do {
        rg_draw_title((long)riv->frame);
        rg_write_outcard();

        /* Any key ends the title screen in this Phase 0 skeleton. */
        if (riv->key_toggle_count > 0) {
            riv->quit = true;
        }
    } while (riv_present());

    return 0;
}
