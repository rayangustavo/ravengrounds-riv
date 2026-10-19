#include "riv/rg_music.h"

#include <string.h>

#include <riv.h>

/*
 * Procedural dark-fantasy loops/stingers via riv_waveform.
 * Floats are allowed here (presentation-only). Volumes are conservative.
 */

typedef struct {
    riv_waveform_type type;
    float delay_rel; /* seconds relative to start of this tick window? */
    float attack;
    float decay;
    float release;
    float start_hz;
    float end_hz;
    float amplitude;
    float duty_cycle;
    float sustain_level;
} rg_mnote_t;

typedef struct {
    const rg_mnote_t *notes;
    int count;
    uint64_t loop_frames; /* 0 for stinger */
    int looping;
    float volume;
} rg_mtrack_t;

#define MFPS 60.0f

static const rg_mnote_t MENU_NOTES[] = {
    /* low drone */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.40f, 0.80f, 0.80f, 110.0f, 118.0f, 0.14f, 0.5f, 0.6f},
    /* pad */
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 0.80f, 1.20f, 1.00f, 165.0f, 155.0f, 0.10f, 0.5f, 0.6f},
    /* breath */
    {RIV_WAVEFORM_NOISE, 0.00f, 0.40f, 2.00f, 1.60f, 600.0f, 400.0f, 0.06f, 0.5f, 0.5f},
};
static const rg_mnote_t SHOP_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.60f, 1.20f, 1.00f, 130.0f, 140.0f, 0.12f, 0.5f, 0.6f},
    {RIV_WAVEFORM_TRIANGLE, 0.80f, 0.20f, 0.60f, 0.40f, 196.0f, 174.0f, 0.09f, 0.5f, 0.6f},
    {RIV_WAVEFORM_TRIANGLE, 1.60f, 0.20f, 0.60f, 0.40f, 220.0f, 196.0f, 0.08f, 0.5f, 0.6f},
    {RIV_WAVEFORM_NOISE, 0.00f, 0.40f, 2.00f, 1.20f, 800.0f, 500.0f, 0.05f, 0.5f, 0.5f},
};
static const rg_mnote_t BATTLE_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.20f, 0.60f, 0.40f, 140.0f, 125.0f, 0.16f, 0.5f, 0.6f},
    {RIV_WAVEFORM_SQUARE, 0.00f, 0.10f, 0.30f, 0.20f, 165.0f, 147.0f, 0.14f, 0.4f, 0.5f},
    {RIV_WAVEFORM_NOISE, 0.20f, 0.01f, 0.25f, 0.12f, 1000.0f, 350.0f, 0.09f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 0.60f, 0.01f, 0.25f, 0.12f, 900.0f, 320.0f, 0.08f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 1.00f, 0.01f, 0.25f, 0.12f, 950.0f, 340.0f, 0.08f, 0.5f, 0.5f},
};
static const rg_mnote_t DRAFT_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 0.80f, 1.40f, 1.00f, 147.0f, 138.0f, 0.10f, 0.5f, 0.6f},
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.60f, 1.20f, 1.00f, 98.0f, 104.0f, 0.09f, 0.5f, 0.6f},
    {RIV_WAVEFORM_NOISE, 0.00f, 0.40f, 2.00f, 1.20f, 700.0f, 450.0f, 0.05f, 0.5f, 0.5f},
};
static const rg_mnote_t GAMEOVER_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.60f, 1.00f, 1.00f, 98.0f, 82.0f, 0.12f, 0.5f, 0.6f},
    {RIV_WAVEFORM_NOISE, 0.00f, 0.60f, 1.40f, 1.20f, 500.0f, 300.0f, 0.07f, 0.5f, 0.5f},
};
static const rg_mnote_t VICTORY_ST_NOTES[] = {
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 0.004f, 0.09f, 0.06f, 330.0f, 330.0f, 0.16f, 0.5f, 0.6f},
    {RIV_WAVEFORM_SQUARE, 0.09f, 0.004f, 0.09f, 0.06f, 392.0f, 392.0f, 0.14f, 0.5f, 0.6f},
    {RIV_WAVEFORM_SQUARE, 0.18f, 0.004f, 0.09f, 0.06f, 523.0f, 523.0f, 0.14f, 0.5f, 0.5f},
    {RIV_WAVEFORM_TRIANGLE, 0.27f, 0.004f, 0.14f, 0.12f, 659.0f, 659.0f, 0.16f, 0.5f, 0.6f},
};
static const rg_mnote_t DEFEAT_ST_NOTES[] = {
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.010f, 0.20f, 0.16f, 220.0f, 165.0f, 0.16f, 0.5f, 0.6f},
    {RIV_WAVEFORM_SAWTOOTH, 0.22f, 0.010f, 0.28f, 0.24f, 165.0f, 110.0f, 0.14f, 0.5f, 0.6f},
    {RIV_WAVEFORM_NOISE, 0.00f, 0.010f, 0.40f, 0.30f, 600.0f, 350.0f, 0.09f, 0.5f, 0.5f},
};

#define MNOTES(n) (n), (int)(sizeof(n) / sizeof((n)[0]))

static const rg_mtrack_t TRACKS[RG_MUS_COUNT] = {
    {NULL, 0, 0, 0, 0.0f},                   /* NONE */
    {MNOTES(MENU_NOTES), 420, 1, 0.12f},     /* MENU ~7s */
    {MNOTES(SHOP_NOTES), 540, 1, 0.12f},     /* SHOP ~9s */
    {MNOTES(BATTLE_NOTES), 360, 1, 0.17f},   /* BATTLE ~6s */
    {MNOTES(DRAFT_NOTES), 420, 1, 0.10f},    /* DRAFT ~7s */
    {MNOTES(GAMEOVER_NOTES), 480, 1, 0.11f}, /* GAMEOVER ~8s */
    {MNOTES(VICTORY_ST_NOTES), 0, 0, 0.15f}, /* stinger */
    {MNOTES(DEFEAT_ST_NOTES), 0, 0, 0.15f},  /* stinger */
};

static void mnote_play(const rg_mnote_t *n, float vol_mul) {
    riv_waveform_desc d;
    memset(&d, 0, sizeof(d));
    d.type = n->type;
    d.delay = n->delay_rel;
    d.attack = n->attack;
    d.decay = n->decay;
    d.sustain = 0.0f;
    d.release = n->release;
    d.start_frequency = n->start_hz;
    d.end_frequency = n->end_hz;
    d.amplitude = n->amplitude * vol_mul;
    if (d.amplitude > 1.0f)
        d.amplitude = 1.0f;
    if (d.amplitude < 0.0f)
        d.amplitude = 0.0f;
    d.sustain_level = n->sustain_level;
    d.duty_cycle = n->duty_cycle;
    d.pan = 0.0f;
    (void)riv_waveform(&d);
}

void rg_music_init(rg_music_state_t *m) {
    if (!m)
        return;
    m->track = RG_MUS_NONE;
    m->start_frame = 0;
    m->looping = 0;
    m->volume = 1.0f;
}

void rg_music_set(rg_music_state_t *m, rg_track_t t, uint64_t frame) {
    if (!m)
        return;
    if ((unsigned)t >= (unsigned)RG_MUS_COUNT)
        return;
    m->track = t;
    m->start_frame = frame;
    m->looping = TRACKS[t].looping;
    m->volume = TRACKS[t].volume;
}

void rg_music_tick(rg_music_state_t *m, uint64_t frame) {
    if (!m)
        return;
    if (m->track == RG_MUS_NONE)
        return;
    const rg_mtrack_t *tr = &TRACKS[m->track];
    if (!tr->looping || tr->loop_frames == 0) {
        /* stingers fire once at start frame; don't loop */
        return;
    }
    uint64_t elapsed = frame - m->start_frame;
    uint64_t phase_f = elapsed % tr->loop_frames;
    /* Emit notes scheduled around this phase window? Simple: emit if phase_s near note.delay_rel
     * within small epsilon by frame? Easier: check exact frame match of delay */
    /* Better: see if (phase_f == (uint64_t)(n->delay_rel*MFPS + 1e-3))? but multiple notes can
     * share; also fire on first frame of loop */
    /* Fire all notes whose scheduled frame index equals phase_f */
    int i;
    for (i = 0; i < tr->count; i++) {
        const rg_mnote_t *n = &tr->notes[i];
        uint64_t nf = (uint64_t)(n->delay_rel * MFPS + 1e-3f);
        if (nf >= tr->loop_frames)
            nf = 0; /* clamp rare */
        if (nf == phase_f) {
            mnote_play(n, m->volume);
        }
    }
}
