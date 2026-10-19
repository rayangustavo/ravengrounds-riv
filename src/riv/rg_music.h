#ifndef RG_MUSIC_H
#define RG_MUSIC_H

#include <stdint.h>

/*
 * Deterministic procedural music (F6 extended).
 *
 * Music lives in the platform layer and is driven by `(seed, inputs, frame)`.
 * It never reads or writes the output card. Loops are phase-based on
 * `frame - start_frame` so replays produce identical music.
 */

typedef enum {
    RG_MUS_NONE = 0,
    RG_MUS_MENU,
    RG_MUS_SHOP,
    RG_MUS_BATTLE,
    RG_MUS_DRAFT,
    RG_MUS_GAMEOVER,
    RG_MUS_VICTORY_ST, /* one-shot stinger */
    RG_MUS_DEFEAT_ST,  /* one-shot stinger */
    RG_MUS_COUNT
} rg_track_t;

typedef struct {
    rg_track_t track;
    uint64_t start_frame;
    int looping; /* non-zero if should loop */
    float volume;
} rg_music_state_t;

void rg_music_init(rg_music_state_t *m);
void rg_music_set(rg_music_state_t *m, rg_track_t t, uint64_t frame);
void rg_music_tick(rg_music_state_t *m, uint64_t frame);

#endif /* RG_MUSIC_H */
