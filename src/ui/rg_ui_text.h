#ifndef RG_UI_TEXT_H
#define RG_UI_TEXT_H

#include "gameplay/rg_fixed.h"

/*
 * Integer-only number formatting for the HUD. The resolved stats and health are
 * fixed-point (see ADR-0005) and the cartridge does not link libm, so the UI
 * never uses floating point to print them.
 *
 * All functions are snprintf-like: they write a NUL-terminated string into
 * `buf` (when `size > 0`) and return the number of characters (excluding the
 * terminator) the full string would need, so a truncated result is detectable.
 */

/* Writes `value` as a decimal integer. */
int rg_ui_text_int(char *buf, int size, int value);

/* Writes a fixed-point value with 0..3 fractional digits, rounding half away
 * from zero at the requested precision. */
int rg_ui_text_fx(char *buf, int size, rg_fx_t value, int decimals);

/* Writes "current/max", both rounded to whole numbers (HP/MP read-outs). */
int rg_ui_text_ratio(char *buf, int size, rg_fx_t current, rg_fx_t maximum);

/*
 * Greedy word wrap. Starting at `*offset` (advanced by the call), writes the
 * next line of `text` — at most `max_cols` characters, broken on spaces, with
 * runs longer than `max_cols` broken mid-word — into `out` and returns its
 * length. `out` is always NUL-terminated when `out_size > 0`. Returns 0 when
 * the text is exhausted, leaving `out` empty.
 */
int rg_ui_text_next_line(const char *text, int *offset, int max_cols, char *out, int out_size);

#endif /* RG_UI_TEXT_H */
