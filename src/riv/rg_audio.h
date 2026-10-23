#ifndef RG_AUDIO_H
#define RG_AUDIO_H

#include <stdbool.h>

/*
 * Presentation audio (plan F6).
 *
 * Sound effects belong to the platform layer: they are the only I/O the
 * cartridge performs besides the frame buffer and the input, so they live next
 * to them in `src/riv` and are the only place (with `rg_app`) that calls
 * `riv_waveform`.
 *
 * Determinism: every effect is emitted from state the update path already
 * derived from `(seed, inputs, frame)`, so a replay fires the identical
 * sequence on the identical frames. Nothing here reads or writes the outcard,
 * and no effect can reach a resolved outcome (ADR-0008) — audio may change how
 * a run *sounds*, never what it *was*.
 */

typedef enum {
    RG_SFX_CONFIRM = 0, /* menu / race / draft accept, armour equip, overlay ok */
    RG_SFX_CANCEL,      /* backing out of race select */
    RG_SFX_BUY,         /* shop purchase */
    RG_SFX_SELL,        /* shop sale */
    RG_SFX_REFRESH,     /* shop offer reroll */
    RG_SFX_FIGHT,       /* commit the round, march into battle */
    RG_SFX_HIT,         /* a turn landed damage */
    RG_SFX_MISS,        /* a turn resolved with no damage */
    RG_SFX_VICTORY,     /* battle won: short fanfare */
    RG_SFX_DEFEAT,      /* battle lost */
    /* UI novos */
    RG_SFX_NAV,
    RG_SFX_PANEL,
    RG_SFX_START,
    RG_SFX_SWAP,
    RG_SFX_ARMOR_EQUIP,
    RG_SFX_MODAL_OPEN,
    RG_SFX_MODAL_CLOSE,
    RG_SFX_INSPECT_TOGGLE,
    RG_SFX_MERGE,
    RG_SFX_INVALID,
    RG_SFX_TRANSITION,
    RG_SFX_GAMEOVER_ENTER,
    /* battle novos */
    RG_SFX_BATTLE_START,
    RG_SFX_TURN_EXEC,
    RG_SFX_CAST_PHYS,
    RG_SFX_CAST_MAGIC,
    RG_SFX_CAST_BURN,
    RG_SFX_CAST_BLEED,
    RG_SFX_CAST_POISON,
    RG_SFX_CAST_BUFF,
    RG_SFX_CAST_DEBUFF,
    RG_SFX_HIT_CRIT,
    RG_SFX_BLOCK,
    RG_SFX_STATUS_APPLY,
    RG_SFX_UNIT_DEATH,
    RG_SFX_LOW_HP,
    RG_SFX_COUNT
} rg_sfx_t;

/* Queues the effect's waveform(s) for the current frame. Safe to call more
 * than once per frame; unknown ids are ignored. */
void rg_audio_play(rg_sfx_t sfx);

typedef struct {
    float master;
    float music;
    float sfx;
    bool muted;
} rg_audio_vol_t;

void rg_audio_set_vol(const rg_audio_vol_t *v);
const rg_audio_vol_t *rg_audio_get_vol(void);

#endif /* RG_AUDIO_H */
