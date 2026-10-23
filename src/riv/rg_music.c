#include "riv/rg_music.h"

#include <string.h>

#include <riv.h>

#include "riv/rg_audio.h"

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
    /* Drone grave profundo, muito lento */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 1.20f, 3.00f, 2.40f, 82.0f, 88.0f, 0.10f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 6.00f, 1.00f, 2.80f, 2.20f, 78.0f, 84.0f, 0.09f, 0.5f, 0.65f},
    /* Pad abafado */
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 2.00f, 4.00f, 3.00f, 123.0f, 117.0f, 0.08f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 9.00f, 1.80f, 3.60f, 2.80f, 110.0f, 104.0f, 0.07f, 0.5f, 0.65f},
    /* Respiração/ambiente (bem abafado) */
    {RIV_WAVEFORM_NOISE, 0.00f, 1.60f, 5.00f, 4.00f, 420.0f, 280.0f, 0.035f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 12.00f, 1.40f, 4.60f, 3.60f, 360.0f, 240.0f, 0.030f, 0.5f, 0.5f},
};
static const rg_mnote_t SHOP_NOTES[] = {
    /* Drone baixo, estável e tenso */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 1.60f, 3.60f, 3.00f, 98.0f, 104.0f, 0.09f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 8.00f, 1.40f, 3.20f, 2.80f, 92.0f, 98.0f, 0.085f, 0.5f, 0.65f},
    /* Plucks graves e espaçados */
    {RIV_WAVEFORM_TRIANGLE, 2.40f, 0.40f, 1.20f, 1.00f, 147.0f, 131.0f, 0.070f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 7.20f, 0.40f, 1.20f, 0.90f, 131.0f, 123.0f, 0.065f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 12.00f, 0.40f, 1.10f, 0.90f, 139.0f, 123.0f, 0.060f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 16.80f, 0.40f, 1.10f, 0.90f, 131.0f, 117.0f, 0.060f, 0.5f, 0.65f},
    /* Ambiente frio e abafado */
    {RIV_WAVEFORM_NOISE, 0.00f, 2.00f, 6.00f, 4.00f, 560.0f, 360.0f, 0.028f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 12.00f, 1.80f, 5.60f, 3.80f, 480.0f, 320.0f, 0.024f, 0.5f, 0.5f},
};
static const rg_mnote_t BATTLE_NOTES[] = {
    /* Drone de pressão, muito mais longo */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 0.80f, 2.40f, 1.80f, 104.0f, 92.0f, 0.13f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 6.00f, 0.80f, 2.40f, 1.80f, 98.0f, 88.0f, 0.125f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 12.00f, 0.80f, 2.40f, 1.80f, 92.0f, 84.0f, 0.120f, 0.5f, 0.65f},
    /* Ostinato grave abafado */
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 0.60f, 1.60f, 1.20f, 123.0f, 110.0f, 0.090f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 4.00f, 0.60f, 1.60f, 1.20f, 117.0f, 104.0f, 0.085f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 8.00f, 0.60f, 1.60f, 1.20f, 110.0f, 98.0f, 0.085f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 12.00f, 0.60f, 1.60f, 1.20f, 104.0f, 92.0f, 0.080f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 16.00f, 0.60f, 1.60f, 1.20f, 98.0f, 88.0f, 0.080f, 0.5f, 0.65f},
    /* Tensão textural (muito abafada, espaçada) */
    {RIV_WAVEFORM_NOISE, 1.60f, 0.10f, 0.80f, 0.60f, 700.0f, 320.0f, 0.050f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 5.60f, 0.10f, 0.80f, 0.60f, 640.0f, 300.0f, 0.048f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 9.60f, 0.10f, 0.80f, 0.60f, 600.0f, 280.0f, 0.046f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 13.60f, 0.10f, 0.80f, 0.60f, 560.0f, 260.0f, 0.044f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 17.60f, 0.10f, 0.80f, 0.60f, 520.0f, 240.0f, 0.042f, 0.5f, 0.5f},
};
static const rg_mnote_t DRAFT_NOTES[] = {
    /* Ambiente sombrio, lento e espaçado */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 2.00f, 4.00f, 3.20f, 82.0f, 88.0f, 0.080f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 10.00f, 1.80f, 3.60f, 2.80f, 78.0f, 84.0f, 0.075f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 0.00f, 2.40f, 5.00f, 3.60f, 110.0f, 104.0f, 0.070f, 0.5f, 0.65f},
    {RIV_WAVEFORM_TRIANGLE, 12.00f, 2.20f, 4.40f, 3.20f, 104.0f, 98.0f, 0.065f, 0.5f, 0.65f},
    {RIV_WAVEFORM_NOISE, 0.00f, 2.00f, 6.00f, 4.40f, 480.0f, 320.0f, 0.024f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 14.00f, 1.80f, 5.20f, 4.00f, 420.0f, 280.0f, 0.022f, 0.5f, 0.5f},
};
static const rg_mnote_t GAMEOVER_NOTES[] = {
    /* Drone opressivo, muito lento e descendente */
    {RIV_WAVEFORM_SAWTOOTH, 0.00f, 2.40f, 6.00f, 5.00f, 78.0f, 65.0f, 0.095f, 0.5f, 0.65f},
    {RIV_WAVEFORM_SAWTOOTH, 12.00f, 2.20f, 5.60f, 4.80f, 74.0f, 62.0f, 0.090f, 0.5f, 0.65f},
    {RIV_WAVEFORM_NOISE, 0.00f, 2.40f, 7.00f, 5.60f, 420.0f, 240.0f, 0.040f, 0.5f, 0.5f},
    {RIV_WAVEFORM_NOISE, 14.00f, 2.20f, 6.40f, 5.20f, 360.0f, 200.0f, 0.036f, 0.5f, 0.5f},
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
    {NULL, 0, 0, 0, 0.0f},                     /* NONE */
    {MNOTES(MENU_NOTES), 1500, 1, 0.100f},     /* MENU ~25.0s */
    {MNOTES(SHOP_NOTES), 1440, 1, 0.095f},     /* SHOP ~24.0s */
    {MNOTES(BATTLE_NOTES), 1200, 1, 0.135f},   /* BATTLE ~20.0s */
    {MNOTES(DRAFT_NOTES), 1440, 1, 0.085f},    /* DRAFT ~24.0s */
    {MNOTES(GAMEOVER_NOTES), 1500, 1, 0.090f}, /* GAMEOVER ~25.0s */
    {MNOTES(VICTORY_ST_NOTES), 0, 0, 0.120f},  /* stinger */
    {MNOTES(DEFEAT_ST_NOTES), 0, 0, 0.120f},   /* stinger */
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
    {
        const rg_audio_vol_t *v = rg_audio_get_vol();
        float eff = n->amplitude * vol_mul;
        if (v != NULL) {
            eff = eff * v->music * v->master;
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
        d.amplitude = eff;
    }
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
