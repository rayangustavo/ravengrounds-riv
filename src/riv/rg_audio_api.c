#include "riv/rg_audio.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    float master;
    float music;
    float sfx;
    bool muted;
} rg_audio_vol_priv_t;

static rg_audio_vol_priv_t s_vol = {0.90f, 0.70f, 0.95f, false};

void rg_audio_set_vol(const rg_audio_vol_t *v) {
    if (v == NULL) {
        return;
    }
    s_vol.master = v->master;
    if (s_vol.master < 0.0f) {
        s_vol.master = 0.0f;
    }
    if (s_vol.master > 1.0f) {
        s_vol.master = 1.0f;
    }
    s_vol.music = v->music;
    if (s_vol.music < 0.0f) {
        s_vol.music = 0.0f;
    }
    if (s_vol.music > 1.0f) {
        s_vol.music = 1.0f;
    }
    s_vol.sfx = v->sfx;
    if (s_vol.sfx < 0.0f) {
        s_vol.sfx = 0.0f;
    }
    if (s_vol.sfx > 1.0f) {
        s_vol.sfx = 1.0f;
    }
    s_vol.muted = v->muted;
}

const rg_audio_vol_t *rg_audio_get_vol(void) { return (const rg_audio_vol_t *)&s_vol; }
