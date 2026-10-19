#include "ui/rg_ui_text.h"

#include <stdio.h>
#include <string.h>

int rg_ui_text_int(char *buf, int size, int value) {
    if (size <= 0) {
        return 0;
    }
    return snprintf(buf, (size_t)size, "%d", value);
}

int rg_ui_text_fx(char *buf, int size, rg_fx_t value, int decimals) {
    static const long long rg_ui_pow10[4] = {1, 10, 100, 1000};
    long long scale;
    long long magnitude;
    long long scaled;
    long long integer_part;
    long long fraction_part;
    const char *sign;

    if (size <= 0) {
        return 0;
    }

    if (decimals < 0) {
        decimals = 0;
    } else if (decimals > 3) {
        decimals = 3;
    }

    /* Round half away from zero at the requested precision, then split. The
     * magnitudes involved (|value| < 2^31, scale <= 1000) fit comfortably in
     * int64 and the fixed-point denominator is 2^16. */
    scale = rg_ui_pow10[decimals];
    magnitude = (value < 0) ? -((long long)value) : (long long)value;
    scaled = (magnitude * scale + (RG_FX_ONE / 2)) >> 16;
    integer_part = scaled / scale;
    fraction_part = scaled % scale;
    sign = (value < 0) ? "-" : "";

    if (decimals == 0) {
        return snprintf(buf, (size_t)size, "%s%lld", sign, integer_part);
    }
    return snprintf(buf, (size_t)size, "%s%lld.%0*lld", sign, integer_part, decimals,
                    fraction_part);
}

int rg_ui_text_ratio(char *buf, int size, rg_fx_t current, rg_fx_t maximum) {
    char current_buf[24];
    char maximum_buf[24];
    int current_len;
    int maximum_len;

    if (size <= 0) {
        return 0;
    }

    current_len = rg_ui_text_fx(current_buf, (int)sizeof(current_buf), current, 0);
    maximum_len = rg_ui_text_fx(maximum_buf, (int)sizeof(maximum_buf), maximum, 0);

    snprintf(buf, (size_t)size, "%s/%s", current_buf, maximum_buf);
    return current_len + 1 + maximum_len;
}

/* Longest effect word in the effects DSL is "vulnerable" (10 chars); the
 * buffer holds it plus the terminator while it is upper-cased in place. */
#define RG_UI_TEXT_EFFECT_TYPE_MAX 16

int rg_ui_text_effect_badge(char *buf, int size, bool target_self, const char *effect_type,
                            rg_fx_t amount) {
    char value[24];
    char type[RG_UI_TEXT_EFFECT_TYPE_MAX + 1];
    int i;

    for (i = 0; i < RG_UI_TEXT_EFFECT_TYPE_MAX && effect_type != NULL && effect_type[i] != '\0';
         i++) {
        char c = effect_type[i];

        type[i] = (i == 0 && c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
    }
    type[i] = '\0';
    rg_ui_text_fx(value, (int)sizeof(value), amount, 0);
    return snprintf(buf, (size_t)size, "%s +%s %s", target_self ? "Self" : "Target", value, type);
}

int rg_ui_text_next_line(const char *text, int *offset, int max_cols, char *out, int out_size) {
    int n;
    int start;
    int newline;
    int length;
    int raw_length;
    int copy;

    if (out_size <= 0) {
        return 0;
    }
    out[0] = '\0';
    if (max_cols <= 0) {
        max_cols = 1;
    }

    n = (int)strlen(text);
    start = *offset;
    while (start < n && (text[start] == ' ' || text[start] == '\n' || text[start] == '\r' ||
                         text[start] == '\t')) {
        start++;
    }
    if (start >= n) {
        *offset = start;
        return 0;
    }

    newline = start;
    while (newline < n && text[newline] != '\n') {
        newline++;
    }

    if (newline - start <= max_cols) {
        raw_length = newline - start;
    } else {
        int limit = start + max_cols;
        int space = -1;
        int i;
        for (i = limit; i > start; i--) {
            if (text[i] == ' ') {
                space = i;
                break;
            }
        }
        raw_length = (space > start) ? (space - start) : max_cols;
    }

    /* Trim trailing spaces from the rendered line, but consume them so the next
     * call does not re-emit them. */
    length = raw_length;
    while (length > 0 && text[start + length - 1] == ' ') {
        length--;
    }

    copy = length;
    if (copy > out_size - 1) {
        copy = out_size - 1;
    }
    memcpy(out, text + start, (size_t)copy);
    out[copy] = '\0';

    *offset = start + raw_length;
    return length;
}
