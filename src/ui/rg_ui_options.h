#ifndef RG_UI_OPTIONS_H
#define RG_UI_OPTIONS_H

#include <stdbool.h>
#include <stdint.h>

#include "riv/rg_audio.h"
#include "ui/rg_ui.h"

/*
 * Options menu (ESC). Presentation only, no gameplay state changes.
 * Volumes apply to audio immediately; visual toggles are stored for
 * future presentation effects.
 */

typedef enum {
    RG_OPT_MASTER = 0,
    RG_OPT_MUSIC,
    RG_OPT_SFX,
    RG_OPT_MUTED,
    RG_OPT_SCREENSHAKE,
    RG_OPT_UI_FLASH,
    RG_OPT_DAMAGE_NUMBERS,
    RG_OPT_CRT_VIGNETTE,
    RG_OPT_RESET_DEFAULTS,
    RG_OPT_BACK,
    RG_OPT_COUNT
} rg_opt_item_t;

typedef struct {
    int selected;
    rg_audio_vol_t vol;
    bool screenshake;
    bool ui_flash;
    bool damage_numbers;
    bool crt_vignette;
    uint64_t frame;
} rg_ui_options_t;

void rg_ui_options_init(rg_ui_options_t *opt, uint64_t frame);
rg_ui_action_t rg_ui_options_handle(rg_ui_options_t *opt, rg_ui_action_t action);
void rg_ui_options_draw(const rg_ui_options_t *opt, uint64_t frame);

#endif /* RG_UI_OPTIONS_H */
