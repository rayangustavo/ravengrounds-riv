#include "ui/rg_ui_options.h"

#include <stddef.h>

#include "riv/rg_audio.h"
#include "ui/rg_ui_text.h"

/*
 * The options kernel (ESC). Pure bookkeeping: it owns the selected row, the
 * volume/toggle values and the frame stamps the renderer animates from. It
 * never touches gameplay state and never reaches the output card.
 *
 * The audio calls are presentation feedback only: volumes are pushed to
 * `rg_audio` *before* the confirmation blip so the blip already carries the
 * new level, and a muting blip is silent by design.
 */
static void rg_ui_options_set_defaults(rg_ui_options_t *opt) {
    if (opt == NULL) {
        return;
    }
    opt->vol.master = 0.90f;
    opt->vol.music = 0.70f;
    opt->vol.sfx = 0.95f;
    opt->vol.muted = false;
    opt->screenshake = true;
    opt->ui_flash = true;
    opt->damage_numbers = true;
    opt->crt_vignette = true;
}

void rg_ui_options_init(rg_ui_options_t *opt, uint64_t frame) {
    if (opt == NULL) {
        return;
    }
    opt->selected = RG_OPT_MASTER;
    rg_ui_options_set_defaults(opt);
    opt->frame = frame;
    opt->move_frame = frame;
    opt->move_dir = 0;
    opt->action_frame = frame;
    opt->action_item = -1;
}

static void rg_ui_options_step(rg_ui_options_t *opt, float delta) {
    float *v = NULL;

    switch (opt->selected) {
    case RG_OPT_MASTER:
        v = &opt->vol.master;
        break;
    case RG_OPT_MUSIC:
        v = &opt->vol.music;
        break;
    case RG_OPT_SFX:
        v = &opt->vol.sfx;
        break;
    default:
        break;
    }
    if (v == NULL) {
        return;
    }
    *v += delta;
    if (*v < 0.0f) {
        *v = 0.0f;
    }
    if (*v > 1.0f) {
        *v = 1.0f;
    }
    rg_audio_set_vol(&opt->vol);
    rg_audio_play(RG_SFX_NAV);
}

static void rg_ui_options_toggle(rg_ui_options_t *opt) {
    switch (opt->selected) {
    case RG_OPT_MUTED:
        opt->vol.muted = !opt->vol.muted;
        break;
    case RG_OPT_SCREENSHAKE:
        opt->screenshake = !opt->screenshake;
        break;
    case RG_OPT_UI_FLASH:
        opt->ui_flash = !opt->ui_flash;
        break;
    case RG_OPT_DAMAGE_NUMBERS:
        opt->damage_numbers = !opt->damage_numbers;
        break;
    case RG_OPT_CRT_VIGNETTE:
        opt->crt_vignette = !opt->crt_vignette;
        break;
    default:
        return;
    }
    rg_audio_set_vol(&opt->vol);
    rg_audio_play(RG_SFX_NAV);
}

/* Stamps the row the action touched so its value glows briefly. */
static void rg_ui_options_stamp(rg_ui_options_t *opt, uint64_t frame) {
    opt->action_frame = frame;
    opt->action_item = opt->selected;
}

rg_ui_action_t rg_ui_options_handle(rg_ui_options_t *opt, rg_ui_action_t action, uint64_t frame) {
    if (opt == NULL) {
        return RG_UI_ACTION_NONE;
    }
    opt->frame = frame;

    switch (action) {
    case RG_UI_ACTION_UP:
        opt->selected = (opt->selected - 1 + RG_OPT_COUNT) % RG_OPT_COUNT;
        opt->move_frame = frame;
        opt->move_dir = -1;
        rg_audio_play(RG_SFX_NAV);
        break;
    case RG_UI_ACTION_DOWN:
        opt->selected = (opt->selected + 1) % RG_OPT_COUNT;
        opt->move_frame = frame;
        opt->move_dir = 1;
        rg_audio_play(RG_SFX_NAV);
        break;
    case RG_UI_ACTION_LEFT:
        if (opt->selected <= RG_OPT_SFX) {
            rg_ui_options_step(opt, -0.05f);
            rg_ui_options_stamp(opt, frame);
        } else if (opt->selected >= RG_OPT_MUTED && opt->selected <= RG_OPT_CRT_VIGNETTE) {
            rg_ui_options_toggle(opt);
            rg_ui_options_stamp(opt, frame);
        } else {
            rg_audio_play(RG_SFX_NAV);
        }
        break;
    case RG_UI_ACTION_RIGHT:
        if (opt->selected <= RG_OPT_SFX) {
            rg_ui_options_step(opt, 0.05f);
            rg_ui_options_stamp(opt, frame);
        } else if (opt->selected >= RG_OPT_MUTED && opt->selected <= RG_OPT_CRT_VIGNETTE) {
            rg_ui_options_toggle(opt);
            rg_ui_options_stamp(opt, frame);
        } else {
            rg_audio_play(RG_SFX_NAV);
        }
        break;
    case RG_UI_ACTION_CONFIRM:
    case RG_UI_ACTION_FIGHT:
        if (opt->selected == RG_OPT_RESET_DEFAULTS) {
            rg_ui_options_set_defaults(opt);
            rg_audio_set_vol(&opt->vol);
            rg_audio_play(RG_SFX_NAV);
            rg_ui_options_stamp(opt, frame);
            break;
        }
        if (opt->selected == RG_OPT_BACK) {
            rg_audio_play(RG_SFX_NAV);
            return RG_UI_ACTION_CANCEL;
        }
        if (opt->selected >= RG_OPT_MUTED && opt->selected <= RG_OPT_CRT_VIGNETTE) {
            rg_ui_options_toggle(opt);
            rg_ui_options_stamp(opt, frame);
            break;
        }
        rg_audio_play(RG_SFX_NAV);
        break;
    case RG_UI_ACTION_CANCEL:
        rg_audio_play(RG_SFX_NAV);
        return RG_UI_ACTION_CANCEL;
    default:
        break;
    }
    return RG_UI_ACTION_NONE;
}
