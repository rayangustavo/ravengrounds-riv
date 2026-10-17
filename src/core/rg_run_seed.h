#ifndef RG_RUN_SEED_H
#define RG_RUN_SEED_H

#include <stddef.h>
#include <stdint.h>

/*
 * The externally supplied run seed.
 *
 * The seed is the first half of the determinism contract: a run must be a pure
 * function of (seed, inputs, frame), so it cannot come from a wall clock or
 * from `riv_rand`. It is carried in the RIV *input card* (`riv->incard`), the
 * byte-for-byte payload a replay re-submits and the only channel that survives
 * on-chain verification.
 *
 * Note that libriv exposes no dedicated "game parameters" field: the input
 * card is the external-parameter channel (see docs/handoff.md Phase 5).
 *
 * This module stays in the pure `src/core` layer — it parses a raw byte buffer,
 * so it is host-testable and never touches `riv.h`.
 */

/* Fallback when the input card carries no (or an unreadable) seed. This is the
 * pre-Phase-5 constant, kept so a bare `rivemu` run stays reproducible. */
#define RG_RUN_SEED_DEFAULT UINT64_C(0x524156454E465245)

/* Maximum bytes of input card the parser will look at (stack-bounded). */
#define RG_RUN_SEED_PARSE_MAX 256

/* Buffer size, terminator included, for `rg_run_seed_format`. */
#define RG_RUN_SEED_HEX_MAX 19

/*
 * Parses the seed out of `data` (the raw input card, `len` bytes).
 *
 * Accepted forms, matched case-insensitively, ignoring surrounding whitespace,
 * an optional leading "JSON" card marker and optional quotes:
 *
 *   {"seed": 1234}          JSON number
 *   {"seed": "1234"}        decimal string
 *   {"seed": "0xDEADBEEF"}  hex string with the 0x prefix
 *   {"seed": "deadbeef"}    bare hex string (any a-f/A-F letter implies base 16)
 *   seed=0xdeadbeef         plain key=value line (no JSON)
 *
 * Returns `RG_RUN_SEED_DEFAULT` when the buffer is empty or holds no
 * recognisable seed. Never reads past `len`, never writes, and never depends on
 * locale, so the parse is identical on the host and on the RISC-V target.
 */
uint64_t rg_run_seed_parse(const char *data, size_t len);

/*
 * Formats `seed` as the canonical hex string used by the output card's
 * `run.seed` field (see ADR-0004), e.g. "0x524156454e465245".
 *
 * Writes at most `buf_size` bytes including the terminator. Returns the number
 * of characters `snprintf` would have written, excluding the terminator, so a
 * value >= `buf_size` signals truncation.
 */
size_t rg_run_seed_format(char *buf, size_t buf_size, uint64_t seed);

#endif /* RG_RUN_SEED_H */
