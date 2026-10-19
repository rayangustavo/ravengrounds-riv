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
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.004f, 0.050f, 0.040f, 660.0f, 988.0f, 0.30f, 0.50f},
};

/* Backing out: the same blip turned around. */
static const rg_sfx_note_t RG_SFX_CANCEL_NOTES[] = {
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.004f, 0.070f, 0.050f, 440.0f, 220.0f, 0.28f, 0.50f},
};

/* Coin for the purse: two steps up, the classic two-tone ching. */
static const rg_sfx_note_t RG_SFX_BUY_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.003f, 0.050f, 0.030f, 988.0f, 988.0f, 0.30f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.060f, 0.003f, 0.100f, 0.060f, 1319.0f, 1319.0f, 0.26f, 0.50f},
};

/* Selling: the ching run backwards, one step down. */
static const rg_sfx_note_t RG_SFX_SELL_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.000f, 0.003f, 0.060f, 0.050f, 740.0f, 523.0f, 0.28f, 0.50f},
};

/* Rerolling the offers: a noise sweep, like cards being shuffled. */
static const rg_sfx_note_t RG_SFX_REFRESH_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.010f, 0.160f, 0.080f, 3000.0f, 700.0f, 0.22f, 0.50f},
};

/* Marching into battle: a blade scrape answered by a rising call. */
static const rg_sfx_note_t RG_SFX_FIGHT_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.060f, 0.030f, 1800.0f, 600.0f, 0.30f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.040f, 0.005f, 0.140f, 0.080f, 330.0f, 660.0f, 0.30f, 0.50f},
};

/* Impact: a noise crack over a low thump, both on the same frame. */
static const rg_sfx_note_t RG_SFX_HIT_NOTES[] = {
    {RIV_WAVEFORM_NOISE, 0.000f, 0.002f, 0.100f, 0.050f, 1400.0f, 300.0f, 0.40f, 0.50f},
    {RIV_WAVEFORM_SQUARE, 0.000f, 0.002f, 0.080f, 0.040f, 140.0f, 70.0f, 0.35f, 0.50f},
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

#define RG_SFX_NOTES(notes) (notes), (int)(sizeof(notes) / sizeof((notes)[0]))

/* Indexed by `rg_sfx_t`; the order must match the enum in rg_audio.h. */
static const rg_sfx_def_t RG_SFX_DEFS[RG_SFX_COUNT] = {
    {RG_SFX_NOTES(RG_SFX_CONFIRM_NOTES)}, /* RG_SFX_CONFIRM  */
    {RG_SFX_NOTES(RG_SFX_CANCEL_NOTES)},  /* RG_SFX_CANCEL   */
    {RG_SFX_NOTES(RG_SFX_BUY_NOTES)},     /* RG_SFX_BUY      */
    {RG_SFX_NOTES(RG_SFX_SELL_NOTES)},    /* RG_SFX_SELL     */
    {RG_SFX_NOTES(RG_SFX_REFRESH_NOTES)}, /* RG_SFX_REFRESH  */
    {RG_SFX_NOTES(RG_SFX_FIGHT_NOTES)},   /* RG_SFX_FIGHT    */
    {RG_SFX_NOTES(RG_SFX_HIT_NOTES)},     /* RG_SFX_HIT      */
    {RG_SFX_NOTES(RG_SFX_MISS_NOTES)},    /* RG_SFX_MISS     */
    {RG_SFX_NOTES(RG_SFX_VICTORY_NOTES)}, /* RG_SFX_VICTORY  */
    {RG_SFX_NOTES(RG_SFX_DEFEAT_NOTES)},  /* RG_SFX_DEFEAT   */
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
    desc.amplitude = note->amplitude;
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
