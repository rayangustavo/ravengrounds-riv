#include "tests/rg_test.h"
#include "ui/rg_ui_text.h"

/* Fixed-point value from a count of quarter units (1/4 = 16384). */
static rg_fx_t fx_quarters(int quarters) { return (rg_fx_t)((long long)quarters * 16384); }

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
    RG_CHECK_EQ_INT(
        rg_ui_text_ratio(buf, (int)sizeof(buf), rg_fx_from_int(12), rg_fx_from_int(20)), 5);
    RG_CHECK_STR_EQ(buf, "12");
}

int main(void) {
    RG_RUN(int_formats_whole_numbers);
    RG_RUN(fx_formats_and_rounds);
    RG_RUN(fx_rounds_half_away_and_carries);
    RG_RUN(fx_clamps_precision);
    RG_RUN(ratio_formats_current_over_max);
    RG_RUN(short_buffers_truncate_safely);
    return rg_test_report();
}
