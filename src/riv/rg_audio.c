#include "riv/rg_audio.h"

#include <string.h>

#include <riv.h>

/*
 * F6 — the cartridge's sound effects, built entirely from `riv_waveform`.
 *
 * Each effect is a short list of notes; `riv_waveform_desc.delay` schedules a
 * note relative to the frame the effect was played on, which is what lets the
 * victory fanfare be four notes behind a single `rg_audio_play` call. Envelope
 * fields are seconds, frequency sweeps linearly from start to end over the
 * note, and `amplitude` is deliberately kept at or below 0.4 so stacked
 * effects (impact + fanfare tail) never clip.
 *
 * Floats are legal in this layer: the no-floating-point invariant applies to
 * *resolved outcomes* in `src/core` and `src/gameplay`, and none of these
 * values can reach the outcard (ADR-0008).
 */

typedef struct {
    riv_waveform_type type;
    float delay;      /* seconds from the play call */
    float attack;     /* rise time, seconds */
    float decay;      /* fall to the sustain level, seconds */
    float release;    /* final fall, seconds */
    float start_hz;   /* frequency at the start of the note */
    float end_hz;     /* frequency at the end of the note */
    float amplitude;  /* peak level, (0.0, 1.0] */
    float duty_cycle; /* pulse width, (0.0, 1.0] */
} rg_sfx_note_t;

typedef struct {
    const rg_sfx_note_t *notes;
    int count;
} rg_sfx_def_t;

/* --- the palette of effects ------------------------------------------------ */

/* Accept: a short rising blip, the same gesture the cursor makes visible. */
static const rg_sfx_note_t RG_SFX_CONFIRM_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.060f, 0.050f, 360.0f, 440.0f, 0.16f, 0.5f},
};

/* Backing out: the same blip turned around. */
static const rg_sfx_note_t RG_SFX_CANCEL_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.070f, 0.060f, 320.0f, 220.0f, 0.14f, 0.5f},
};

/* Coin for the purse: two steps up, the classic two-tone ching. */
static const rg_sfx_note_t RG_SFX_BUY_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.003f, 0.060f, 0.040f, 440.0f, 440.0f, 0.16f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.070f, 0.003f, 0.090f, 0.070f, 523.0f, 523.0f, 0.14f, 0.5f},
};

/* Selling: the ching run backwards, one step down. */
static const rg_sfx_note_t RG_SFX_SELL_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.070f, 0.060f, 360.0f, 280.0f, 0.14f, 0.5f},
};

/* Rerolling the offers: a noise sweep, like cards being shuffled. */
static const rg_sfx_note_t RG_SFX_REFRESH_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.012f, 0.180f, 0.100f, 1200.0f, 500.0f, 0.12f, 0.5f},
};

/* Marching into battle: a blade scrape answered by a rising call. */
static const rg_sfx_note_t RG_SFX_FIGHT_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.004f, 0.070f, 0.040f, 900.0f, 420.0f, 0.16f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.040f, 0.006f, 0.160f, 0.100f, 220.0f, 280.0f, 0.16f, 0.5f},
};

/* Impact: a noise crack over a low thump, both on the same frame. */
static const rg_sfx_note_t RG_SFX_HIT_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.070f, 0.050f, 900.0f, 360.0f, 0.18f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.002f, 0.060f, 0.040f, 110.0f, 70.0f, 0.16f, 0.5f},
};

/* A turn that drew no blood: a dry, quiet swish. */
static const rg_sfx_note_t RG_SFX_MISS_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.005f, 0.050f, 0.040f, 2600.0f, 1600.0f, 0.14f, 0.50f},
};

/* Fanfare: G4 - C5 - E5 - G5, the last note held. */
static const rg_sfx_note_t RG_SFX_VICTORY_NOTES[] = {
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.005f, 0.080f, 0.040f, 392.0f, 392.0f, 0.28f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.130f, 0.005f, 0.080f, 0.040f, 523.0f, 523.0f, 0.28f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.260f, 0.005f, 0.080f, 0.040f, 659.0f, 659.0f, 0.28f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.390f, 0.005f, 0.250f, 0.200f, 784.0f, 784.0f, 0.30f, 0.50f},
};

/* Defeat: two slow falls, the second one lower and longer. */
static const rg_sfx_note_t RG_SFX_DEFEAT_NOTES[] = {
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.008f, 0.200f, 0.120f, 330.0f, 220.0f, 0.30f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.220f, 0.008f, 0.280f, 0.220f, 196.0f, 131.0f, 0.28f, 0.50f},
};

/* UI novos */
static const rg_sfx_note_t RG_SFX_NAV_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.040f, 0.035f, 280.0f, 300.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_PANEL_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.040f, 0.030f, 320.0f, 340.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_START_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.045f, 0.035f, 360.0f, 420.0f, 0.14f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_SWAP_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.035f, 0.030f, 260.0f, 280.0f, 0.11f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_ARMOR_EQUIP_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.040f, 0.035f, 340.0f, 360.0f, 0.13f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_MODAL_OPEN_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.004f, 0.050f, 0.040f, 500.0f, 320.0f, 0.09f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.050f, 0.040f, 220.0f, 240.0f, 0.10f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_MODAL_CLOSE_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.040f, 0.035f, 240.0f, 220.0f, 0.10f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_INSPECT_TOGGLE_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.035f, 0.030f, 240.0f, 250.0f, 0.09f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_MERGE_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.060f, 0.045f, 280.0f, 320.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_INVALID_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.030f, 0.020f, 640.0f, 480.0f, 0.10f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_TRANSITION_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.030f, 0.020f, 700.0f, 420.0f, 0.07f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_GAMEOVER_ENTER_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.000f, 0.010f, 0.20f, 0.16f, 165.0f, 98.0f, 0.14f, 0.5f},
    {RIV_WAVEFORM_NOISE, 0.000f, 0.010f, 0.24f, 0.20f, 420.0f, 240.0f, 0.09f, 0.5f},
};

/* battle novos */
static const rg_sfx_note_t RG_SFX_BATTLE_START_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.004f, 0.070f, 0.050f, 800.0f, 380.0f, 0.14f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.006f, 0.090f, 0.070f, 165.0f, 200.0f, 0.14f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_TURN_EXEC_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.040f, 0.030f, 640.0f, 320.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_CAST_PHYS_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.040f, 0.020f, 1000.0f, 400.0f, 0.24f, 0.5f},
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.002f, 0.035f, 0.020f, 140.0f, 90.0f, 0.22f, 0.45f},
};
static const rg_sfx_note_t RG_SFX_CAST_MAGIC_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.004f, 0.050f, 0.030f, 520.0f, 780.0f, 0.20f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_CAST_BURN_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.060f, 0.030f, 1400.0f, 700.0f, 0.20f, 0.5f},
    {RIV_WAVEFORM_SAWTOOTH, 0.000f, 0.002f, 0.050f, 0.030f, 220.0f, 180.0f, 0.16f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_CAST_BLEED_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.040f, 0.020f, 600.0f, 300.0f, 0.18f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_CAST_POISON_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.002f, 0.050f, 0.030f, 260.0f, 200.0f, 0.16f, 0.5f},
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.045f, 0.025f, 800.0f, 500.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_CAST_BUFF_NOTES[] = {
    {RIV_WAVEFORM_PULSE, 0.000f, 0.002f, 0.035f, 0.020f, 330.0f, 400.0f, 0.16f, 0.45f},
};
static const rg_sfx_note_t RG_SFX_CAST_DEBUFF_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.000f, 0.002f, 0.050f, 0.030f, 390.0f, 220.0f, 0.16f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_HIT_CRIT_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.070f, 0.050f, 1000.0f, 360.0f, 0.20f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.002f, 0.060f, 0.040f, 82.0f, 55.0f, 0.18f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.012f, 0.002f, 0.040f, 0.030f, 330.0f, 280.0f, 0.12f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_BLOCK_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.025f, 0.015f, 800.0f, 500.0f, 0.16f, 0.5f},
    {RIV_WAVEFORM_PULSE, 0.000f, 0.002f, 0.025f, 0.015f, 280.0f, 220.0f, 0.14f, 0.45f},
};
static const rg_sfx_note_t RG_SFX_STATUS_APPLY_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.035f, 0.020f, 600.0f, 350.0f, 0.16f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_UNIT_DEATH_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.000f, 0.008f, 0.20f, 0.16f, 360.0f, 120.0f, 0.20f, 0.5f},
    {RIV_WAVEFORM_NOISE, 0.000f, 0.008f, 0.24f, 0.20f, 560.0f, 240.0f, 0.14f, 0.5f},
};
static const rg_sfx_note_t RG_SFX_LOW_HP_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.000f, 0.012f, 0.16f, 0.10f, 92.0f, 104.0f, 0.09f, 0.5f},
};

#define RG_SFX_NOTES(notes) (notes), (int)(sizeof(notes) / sizeof((notes)[0]))

/* Indexed by `rg_sfx_t`; the order must match the enum in rg_audio.h. */
static const rg_sfx_def_t RG_SFX_DEFS[RG_SFX_COUNT] = {
    {RG_SFX_NOTES(RG_SFX_CONFIRM_NOTES)},        /* RG_SFX_CONFIRM  */
    {RG_SFX_NOTES(RG_SFX_CANCEL_NOTES)},         /* RG_SFX_CANCEL   */
    {RG_SFX_NOTES(RG_SFX_BUY_NOTES)},            /* RG_SFX_BUY      */
    {RG_SFX_NOTES(RG_SFX_SELL_NOTES)},           /* RG_SFX_SELL     */
    {RG_SFX_NOTES(RG_SFX_REFRESH_NOTES)},        /* RG_SFX_REFRESH  */
    {RG_SFX_NOTES(RG_SFX_FIGHT_NOTES)},          /* RG_SFX_FIGHT    */
    {RG_SFX_NOTES(RG_SFX_HIT_NOTES)},            /* RG_SFX_HIT      */
    {RG_SFX_NOTES(RG_SFX_MISS_NOTES)},           /* RG_SFX_MISS     */
    {RG_SFX_NOTES(RG_SFX_VICTORY_NOTES)},        /* RG_SFX_VICTORY      */
    {RG_SFX_NOTES(RG_SFX_DEFEAT_NOTES)},         /* RG_SFX_DEFEAT       */
    {RG_SFX_NOTES(RG_SFX_NAV_NOTES)},            /* RG_SFX_NAV          */
    {RG_SFX_NOTES(RG_SFX_PANEL_NOTES)},          /* RG_SFX_PANEL        */
    {RG_SFX_NOTES(RG_SFX_START_NOTES)},          /* RG_SFX_START        */
    {RG_SFX_NOTES(RG_SFX_SWAP_NOTES)},           /* RG_SFX_SWAP         */
    {RG_SFX_NOTES(RG_SFX_ARMOR_EQUIP_NOTES)},    /* RG_SFX_ARMOR_EQUIP  */
    {RG_SFX_NOTES(RG_SFX_MODAL_OPEN_NOTES)},     /* RG_SFX_MODAL_OPEN   */
    {RG_SFX_NOTES(RG_SFX_MODAL_CLOSE_NOTES)},    /* RG_SFX_MODAL_CLOSE  */
    {RG_SFX_NOTES(RG_SFX_INSPECT_TOGGLE_NOTES)}, /* RG_SFX_INSPECT_TOGGLE*/
    {RG_SFX_NOTES(RG_SFX_MERGE_NOTES)},          /* RG_SFX_MERGE        */
    {RG_SFX_NOTES(RG_SFX_INVALID_NOTES)},        /* RG_SFX_INVALID      */
    {RG_SFX_NOTES(RG_SFX_TRANSITION_NOTES)},     /* RG_SFX_TRANSITION   */
    {RG_SFX_NOTES(RG_SFX_GAMEOVER_ENTER_NOTES)}, /* RG_SFX_GAMEOVER_ENTER*/
    {RG_SFX_NOTES(RG_SFX_BATTLE_START_NOTES)},   /* RG_SFX_BATTLE_START */
    {RG_SFX_NOTES(RG_SFX_TURN_EXEC_NOTES)},      /* RG_SFX_TURN_EXEC    */
    {RG_SFX_NOTES(RG_SFX_CAST_PHYS_NOTES)},      /* RG_SFX_CAST_PHYS    */
    {RG_SFX_NOTES(RG_SFX_CAST_MAGIC_NOTES)},     /* RG_SFX_CAST_MAGIC   */
    {RG_SFX_NOTES(RG_SFX_CAST_BURN_NOTES)},      /* RG_SFX_CAST_BURN    */
    {RG_SFX_NOTES(RG_SFX_CAST_BLEED_NOTES)},     /* RG_SFX_CAST_BLEED   */
    {RG_SFX_NOTES(RG_SFX_CAST_POISON_NOTES)},    /* RG_SFX_CAST_POISON  */
    {RG_SFX_NOTES(RG_SFX_CAST_BUFF_NOTES)},      /* RG_SFX_CAST_BUFF    */
    {RG_SFX_NOTES(RG_SFX_CAST_DEBUFF_NOTES)},    /* RG_SFX_CAST_DEBUFF  */
    {RG_SFX_NOTES(RG_SFX_HIT_CRIT_NOTES)},       /* RG_SFX_HIT_CRIT     */
    {RG_SFX_NOTES(RG_SFX_BLOCK_NOTES)},          /* RG_SFX_BLOCK        */
    {RG_SFX_NOTES(RG_SFX_STATUS_APPLY_NOTES)},   /* RG_SFX_STATUS_APPLY */
    {RG_SFX_NOTES(RG_SFX_UNIT_DEATH_NOTES)},     /* RG_SFX_UNIT_DEATH   */
    {RG_SFX_NOTES(RG_SFX_LOW_HP_NOTES)},         /* RG_SFX_LOW_HP       */
};

static void rg_audio_note(const rg_sfx_note_t *note) {
    riv_waveform_desc desc;

    memset(&desc, 0, sizeof(desc));
    desc.type = note->type;
    desc.delay = note->delay;
    desc.attack = note->attack;
    desc.decay = note->decay;
    desc.sustain = 0.0f; /* attack -> decay -> release, no hold */
    desc.release = note->release;
    desc.start_frequency = note->start_hz;
    desc.end_frequency = note->end_hz;
    {
        const rg_audio_vol_t *v = rg_audio_get_vol();
        float eff = note->amplitude;
        if (v != NULL) {
            eff = note->amplitude * v->sfx * v->master;
            if (v->muted) {
                eff = 0.0f;
            }
        }
        if (eff > 1.0f) {
            eff = 1.0f;
        }
        if (eff < 0.0f) {
            eff = 0.0f;
        }
        desc.amplitude = eff;
    }
    desc.sustain_level = 0.5f; /* within (0.0, 1.0] as the API requires */
    desc.duty_cycle = note->duty_cycle;
    desc.pan = 0.0f;
    (void)riv_waveform(&desc);
}

void rg_audio_play(rg_sfx_t sfx) {
    const rg_sfx_def_t *def;
    int i;

    if ((unsigned)sfx >= (unsigned)RG_SFX_COUNT) {
        return;
    }
    def = &RG_SFX_DEFS[sfx];
    for (i = 0; i < def->count; i++) {
        rg_audio_note(&def->notes[i]);
    }
}
