#include "tests/rg_test.h"
#include "ui/rg_ui_text.h"

#include <string.h>

/* Fixed-point value from a count of quarter units (1/4 = 16384). */
static rg_fx_t fx_quarters(int quarters) { return (rg_fx_t)((long long)quarters * 16384); }

/* Wraps `text` and joins the lines with '|' for compact assertions. */
static void wrap_to_string(const char *text, int cols, char *out, int out_size) {
    int offset = 0;
    char line[64];

    out[0] = '\0';
    while (rg_ui_text_next_line(text, &offset, cols, line, (int)sizeof(line)) > 0) {
        size_t used = strlen(out);
        if (used >= (size_t)out_size) {
            break;
        }
        snprintf(out + used, (size_t)out_size - used, "%s%s", used > 0 ? "|" : "", line);
    }
}

static void int_formats_whole_numbers(void) {
    char buf[32];

    RG_CHECK_EQ_INT(rg_ui_text_int(buf, (int)sizeof(buf), 0), 1);
    RG_CHECK_STR_EQ(buf, "0");

    rg_ui_text_int(buf, (int)sizeof(buf), 1234);
    RG_CHECK_STR_EQ(buf, "1234");

    rg_ui_text_int(buf, (int)sizeof(buf), -7);
    RG_CHECK_STR_EQ(buf, "-7");
}

static void fx_formats_and_rounds(void) {
    char buf[32];

    rg_ui_text_fx(buf, (int)sizeof(buf), rg_fx_from_int(12), 0);
    RG_CHECK_STR_EQ(buf, "12");

    /* 3.25 at increasing precision. */
    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(13), 0);
    RG_CHECK_STR_EQ(buf, "3");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(13), 1);
    RG_CHECK_STR_EQ(buf, "3.3");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(13), 2);
    RG_CHECK_STR_EQ(buf, "3.25");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(13), 3);
    RG_CHECK_STR_EQ(buf, "3.250");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(-13), 2);
    RG_CHECK_STR_EQ(buf, "-3.25");

    rg_ui_text_fx(buf, (int)sizeof(buf), rg_fx_from_int(0), 2);
    RG_CHECK_STR_EQ(buf, "0.00");
}

static void fx_rounds_half_away_and_carries(void) {
    char buf[32];

    /* 0.5 rounds up at zero decimals. */
    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(2), 0);
    RG_CHECK_STR_EQ(buf, "1");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(-2), 0);
    RG_CHECK_STR_EQ(buf, "-1");

    /* 0.99998 rounds up to a full unit, carrying into the integer part. */
    rg_ui_text_fx(buf, (int)sizeof(buf), (rg_fx_t)65535, 1);
    RG_CHECK_STR_EQ(buf, "1.0");

    rg_ui_text_fx(buf, (int)sizeof(buf), (rg_fx_t)65535, 0);
    RG_CHECK_STR_EQ(buf, "1");
}

static void fx_clamps_precision(void) {
    char buf[32];

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(2), 5);
    RG_CHECK_STR_EQ(buf, "0.500");

    rg_ui_text_fx(buf, (int)sizeof(buf), fx_quarters(2), -1);
    RG_CHECK_STR_EQ(buf, "1");
}

static void ratio_formats_current_over_max(void) {
    char buf[32];

    RG_CHECK_EQ_INT(rg_ui_text_ratio(buf, (int)sizeof(buf), rg_fx_from_int(12), rg_fx_from_int(20)),
                    5);
    RG_CHECK_STR_EQ(buf, "12/20");

    rg_ui_text_ratio(buf, (int)sizeof(buf), fx_quarters(50), rg_fx_from_int(20));
    RG_CHECK_STR_EQ(buf, "13/20");

    rg_ui_text_ratio(buf, (int)sizeof(buf), rg_fx_from_int(0), rg_fx_from_int(0));
    RG_CHECK_STR_EQ(buf, "0/0");

    rg_ui_text_ratio(buf, (int)sizeof(buf), rg_fx_from_int(-3), rg_fx_from_int(10));
    RG_CHECK_STR_EQ(buf, "-3/10");
}

static void short_buffers_truncate_safely(void) {
    char buf[3];

    RG_CHECK_EQ_INT(rg_ui_text_int(buf, (int)sizeof(buf), 1234), 4);
    RG_CHECK_STR_EQ(buf, "12");

    /* A zero-sized buffer writes nothing. */
    RG_CHECK_EQ_INT(rg_ui_text_int(buf, 0, 9), 0);
    RG_CHECK_EQ_INT(rg_ui_text_fx(buf, 0, rg_fx_from_int(1), 0), 0);
    RG_CHECK_EQ_INT(rg_ui_text_ratio(buf, 0, rg_fx_from_int(1), rg_fx_from_int(2)), 0);

    /* A too-small ratio buffer still reports the required length. */
    RG_CHECK_EQ_INT(rg_ui_text_ratio(buf, (int)sizeof(buf), rg_fx_from_int(12), rg_fx_from_int(20)),
                    5);
    RG_CHECK_STR_EQ(buf, "12");
}

static void wrap_breaks_on_spaces(void) {
    char buf[128];

    wrap_to_string("hello world", 5, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "hello|world");

    wrap_to_string("hello  world", 5, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "hello|world");

    wrap_to_string("one two three", 20, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "one two three");
}

static void wrap_hard_breaks_long_words(void) {
    char buf[128];

    wrap_to_string("abcdefghij", 4, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "abcd|efgh|ij");

    wrap_to_string("ab cdefgh", 4, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "ab|cdef|gh");
}

static void wrap_handles_newlines_and_edges(void) {
    char buf[128];
    int offset = 0;

    wrap_to_string("line one\nline two", 20, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "line one|line two");

    wrap_to_string("  leading", 20, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "leading");

    wrap_to_string("hello   ", 10, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "hello");

    wrap_to_string("", 5, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "");

    /* Once exhausted, the offset sits at the end of the string. */
    offset = 0;
    rg_ui_text_next_line("hi", &offset, 10, buf, (int)sizeof(buf));
    RG_CHECK_STR_EQ(buf, "hi");
    RG_CHECK_EQ_INT(offset, 2);
    RG_CHECK_EQ_INT(rg_ui_text_next_line("hi", &offset, 10, buf, (int)sizeof(buf)), 0);

    /* A line buffer that is too small truncates but still consumes the line. */
    offset = 0;
    RG_CHECK_EQ_INT(rg_ui_text_next_line("hello", &offset, 5, buf, 3), 5);
    RG_CHECK_STR_EQ(buf, "he");
    RG_CHECK_EQ_INT(offset, 5);
}

static void effect_badges_state_target_and_amount(void) {
    char buf[40];

    rg_ui_text_effect_badge(buf, (int)sizeof(buf), false, "bleed", rg_fx_from_int(8));
    RG_CHECK_STR_EQ(buf, "Target +8 Bleed");

    rg_ui_text_effect_badge(buf, (int)sizeof(buf), true, "shield", rg_fx_from_double(25.0));
    RG_CHECK_STR_EQ(buf, "Self +25 Shield");

    rg_ui_text_effect_badge(buf, (int)sizeof(buf), false, "vulnerable", rg_fx_from_int(2));
    RG_CHECK_STR_EQ(buf, "Target +2 Vulnerable");

    /* Amounts round half away from zero, like rg_ui_text_fx at 0 decimals. */
    rg_ui_text_effect_badge(buf, (int)sizeof(buf), true, "burn", fx_quarters(3));
    RG_CHECK_STR_EQ(buf, "Self +1 Burn");

    /* A short buffer truncates but still reports the full length. */
    RG_CHECK_EQ_INT(rg_ui_text_effect_badge(buf, 8, true, "shield", rg_fx_from_int(25)), 15);
    RG_CHECK_STR_EQ(buf, "Self +2");
}

int main(void) {
    RG_RUN(int_formats_whole_numbers);
    RG_RUN(fx_formats_and_rounds);
    RG_RUN(fx_rounds_half_away_and_carries);
    RG_RUN(fx_clamps_precision);
    RG_RUN(ratio_formats_current_over_max);
    RG_RUN(effect_badges_state_target_and_amount);
    RG_RUN(short_buffers_truncate_safely);
    RG_RUN(wrap_breaks_on_spaces);
    RG_RUN(wrap_hard_breaks_long_words);
    RG_RUN(wrap_handles_newlines_and_edges);
    return rg_test_report();
}
