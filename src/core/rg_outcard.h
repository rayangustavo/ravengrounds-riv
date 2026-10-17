#ifndef RG_OUTCARD_H
#define RG_OUTCARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * The output card: the canonical, deterministic statement of a run's result.
 *
 * See ADR-0004 for the schema contract. The card is the payload a future NFT
 * mint turns into token metadata, so its shape is a public interface: fields
 * are added, never repurposed.
 *
 * This module lives in the pure `src/core` layer and formats caller-supplied
 * primitives with bounded appends, so it is host-testable and never touches
 * `riv.h`. The platform layer (`src/riv`) maps gameplay state onto the inputs
 * below and copies the result into `riv->outcard`.
 */

/* Upper bound on ids echoed per build list, guarding the caller's arrays. */
#define RG_OUTCARD_BUILD_MAX 12

/* How the run ended; the string table stays in one place. */
typedef enum {
    RG_OUTCARD_RESULT_ONGOING = 0, /* the run has not ended yet */
    RG_OUTCARD_RESULT_VICTORY = 1,
    RG_OUTCARD_RESULT_DEFEAT = 2,
} rg_outcard_result_t;

/* The `run` section. Omitted entirely when `run_active` is false. */
typedef struct {
    bool run_active;
    uint64_t seed;
    const char *class_name; /* NULL while the player is still a Novice */
    const char *race_id;    /* NULL when unknown */
    int final_round;
    rg_outcard_result_t result;
} rg_outcard_run_t;

/* The `build` section: the player's equipped skills and armour. */
typedef struct {
    const char *skill_ids[RG_OUTCARD_BUILD_MAX];
    int skill_count;
    const char *equipment_ids[RG_OUTCARD_BUILD_MAX];
    int equipment_count;
} rg_outcard_build_t;

/*
 * Writes the card into `buf` (NUL-terminated, `buf_size` bytes) and returns the
 * number of bytes written, excluding the terminator.
 *
 * The card is prefixed "JSON" so the RIV driver recognises it. `run` and
 * `build` may be NULL; a NULL or inactive `run` omits the `run` section, and a
 * NULL `build` omits the `build` section. The sections are independent — the
 * caller decides whether a build is meaningful without an active run. Writes
 * are bounded: a short buffer truncates safely and always leaves `buf`
 * terminated.
 */
size_t rg_outcard_write(char *buf, size_t buf_size, int phase, uint64_t frames, int screen,
                        const rg_outcard_run_t *run, const rg_outcard_build_t *build);

#endif /* RG_OUTCARD_H */
