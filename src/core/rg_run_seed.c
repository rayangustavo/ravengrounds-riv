#include "core/rg_run_seed.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ASCII-only lowercase, so the parse is locale-independent on every target. */
static char rg_seed_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

static int rg_seed_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

/* Case-insensitive prefix match; `strncasecmp` is POSIX, so we roll our own. */
static int rg_seed_starts_with(const char *text, const char *prefix) {
    while (*prefix != '\0') {
        if (*text == '\0' || rg_seed_lower(*text) != rg_seed_lower(*prefix)) {
            return 0;
        }
        text++;
        prefix++;
    }
    return 1;
}

/* A key must start a token, so "xseed" or "seedish" never match the key. The
 * opening quote of a quoted JSON key is also a boundary. */
static int rg_seed_key_boundary_before(char c) {
    return c == '\0' || c == '{' || c == ',' || c == '"' || rg_seed_is_space(c);
}

/* ...and must be followed by its separator (or the closing quote of a key). */
static int rg_seed_key_boundary_after(char c) {
    return c == '\0' || c == ':' || c == '=' || c == '"' || rg_seed_is_space(c);
}

static int rg_seed_is_hex_digit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/* Returns a pointer to the value of the "seed" key, or NULL when absent. */
static const char *rg_seed_find_value(const char *text) {
    const char *cursor;

    for (cursor = text; *cursor != '\0'; cursor++) {
        if (!rg_seed_starts_with(cursor, "seed")) {
            continue;
        }
        if (!rg_seed_key_boundary_before(cursor == text ? '\0' : cursor[-1])) {
            continue;
        }
        if (!rg_seed_key_boundary_after(cursor[4])) {
            continue;
        }
        cursor += 4;
        while (*cursor != '\0' &&
               (rg_seed_is_space(*cursor) || *cursor == ':' || *cursor == '=' || *cursor == '"')) {
            cursor++;
        }
        return cursor;
    }
    return NULL;
}

uint64_t rg_run_seed_parse(const char *data, size_t len) {
    char buffer[RG_RUN_SEED_PARSE_MAX + 1];
    const char *value;
    const char *digits;
    char *end;
    int base;
    unsigned long long parsed;

    if (data == NULL || len == 0) {
        return RG_RUN_SEED_DEFAULT;
    }
    if (len > RG_RUN_SEED_PARSE_MAX) {
        len = RG_RUN_SEED_PARSE_MAX;
    }
    memcpy(buffer, data, len);
    buffer[len] = '\0';

    value = buffer;
    while (rg_seed_is_space(*value)) {
        value++;
    }
    /* Drop the optional "JSON" marker RIV prefixes its cards with. */
    if (rg_seed_starts_with(value, "json")) {
        value += 4;
        while (rg_seed_is_space(*value)) {
            value++;
        }
    }

    value = rg_seed_find_value(value);
    if (value == NULL) {
        return RG_RUN_SEED_DEFAULT;
    }

    base = 10;
    digits = value;
    if (digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
        digits += 2;
        base = 16;
    }
    /* A seed is unsigned: never let strtoull wrap a sign around. */
    if (digits[0] == '-' || digits[0] == '+') {
        return RG_RUN_SEED_DEFAULT;
    }
    /* The value is the maximal run of hex digits, and a hex-only letter among
     * them means base 16. Limiting the scan to that run matters: without it a
     * bare-hex check on `{"seed":42,"other":7}` would see the "e" of "other". */
    if (base == 10) {
        const char *scan;

        for (scan = digits; rg_seed_is_hex_digit(*scan); scan++) {
            if ((*scan >= 'a' && *scan <= 'f') || (*scan >= 'A' && *scan <= 'F')) {
                base = 16;
                break;
            }
        }
    }

    end = NULL;
    parsed = strtoull(digits, &end, base);
    if (end == NULL || end == digits) {
        return RG_RUN_SEED_DEFAULT;
    }
    /* Only JSON framing may follow the number: the end of the card, or the
     * whitespace before a closing quote/brace/comma. Anything else is trailing
     * junk, so "12zz" never silently degrades to 12. */
    while (rg_seed_is_space(*end)) {
        end++;
    }
    if (*end != '\0' && *end != '"' && *end != '}' && *end != ']' && *end != ',') {
        return RG_RUN_SEED_DEFAULT;
    }
    return (uint64_t)parsed;
}

size_t rg_run_seed_format(char *buf, size_t buf_size, uint64_t seed) {
    int written;

    if (buf == NULL || buf_size == 0) {
        return 0;
    }
    written = snprintf(buf, buf_size, "0x%016llx", (unsigned long long)seed);
    if (written < 0) {
        buf[0] = '\0';
        return 0;
    }
    return (size_t)written;
}
