#include <stdint.h>
#include <string.h>

#include "core/rg_run_seed.h"
#include "tests/rg_test.h"

/* Convenience: parse a NUL-terminated card. */
static uint64_t parse(const char *text) { return rg_run_seed_parse(text, strlen(text)); }

static void default_when_input_is_absent(void) {
    RG_CHECK_EQ_INT(rg_run_seed_parse(NULL, 0), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(rg_run_seed_parse("", 0), RG_RUN_SEED_DEFAULT);
}

static void default_when_key_is_missing(void) {
    RG_CHECK_EQ_INT(parse("{\"other\":1}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"needsed\":1}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("hello world"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{}"), RG_RUN_SEED_DEFAULT);
}

static void parses_json_decimal(void) {
    RG_CHECK_EQ_INT(parse("{\"seed\": 1234}"), 1234);
    RG_CHECK_EQ_INT(parse("{\"seed\":1234}"), 1234);
    RG_CHECK_EQ_INT(parse("{\"seed\":\"1234\"}"), 1234);
    RG_CHECK_EQ_INT(parse("{\"seed\": 0}"), 0);
}

static void parses_hex_with_prefix(void) {
    RG_CHECK_EQ_INT(parse("{\"seed\": \"0xDEADBEEF\"}"), 0xDEADBEEF);
    RG_CHECK_EQ_INT(parse("{\"seed\": \"0xdeadbeef\"}"), 0xDEADBEEF);
    RG_CHECK_EQ_INT(parse("{\"seed\": \"0XDEADBEEF\"}"), 0xDEADBEEF);
}

static void parses_bare_hex(void) {
    RG_CHECK_EQ_INT(parse("{\"seed\": \"deadbeef\"}"), 0xDEADBEEF);
    RG_CHECK_EQ_INT(parse("{\"seed\": \"DEADBEEF\"}"), 0xDEADBEEF);
    /* Any hex-only letter implies base 16, even when digits are decimal-shaped. */
    RG_CHECK_EQ_INT(parse("{\"seed\": \"12abc\"}"), 0x12ABC);
    RG_CHECK_EQ_INT(parse("{\"seed\": 12abc}"), 0x12ABC);
}

static void parses_full_width_seed(void) {
    RG_CHECK_EQ_INT(parse("{\"seed\": \"524156454e465245\"}"), UINT64_C(0x524156454e465245));
}

static void tolerates_json_marker_and_whitespace(void) {
    RG_CHECK_EQ_INT(parse("  JSON\n{ \"seed\" : 42 }"), 42);
    RG_CHECK_EQ_INT(parse("JSON{\"seed\":42}"), 42);
    RG_CHECK_EQ_INT(parse("\t\r\n{\"seed\":42}"), 42);
}

static void tolerates_json_framing_after_value(void) {
    RG_CHECK_EQ_INT(parse("{\"seed\":42,\"other\":7}"), 42);
    RG_CHECK_EQ_INT(parse("{\"seed\":42}"), 42);
    RG_CHECK_EQ_INT(parse("{\"seed\" : \"42\" ,"), 42);
    /* Hex letters in a later member must not turn the seed itself into hex. */
    RG_CHECK_EQ_INT(parse("{\"seed\":42,\"other\":\"deadbeef\"}"), 42);
}

static void parses_plain_key_value_line(void) {
    RG_CHECK_EQ_INT(parse("seed=0x10"), 16);
    RG_CHECK_EQ_INT(parse("seed=10"), 10);
    RG_CHECK_EQ_INT(parse("SEED=0x10"), 16);
}

static void rejects_malformed_values(void) {
    /* Trailing junk that is not a valid digit of the value's base. */
    RG_CHECK_EQ_INT(parse("{\"seed\": 12zz}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"seed\": \"12 zz\"}"), RG_RUN_SEED_DEFAULT);
    /* A seed is unsigned; signs never wrap around. */
    RG_CHECK_EQ_INT(parse("{\"seed\": -5}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"seed\": +5}"), RG_RUN_SEED_DEFAULT);
    /* An empty value is not a seed. */
    RG_CHECK_EQ_INT(parse("{\"seed\": \"\"}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"seed\": }"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"seed\": 0x}"), RG_RUN_SEED_DEFAULT);
}

static void key_must_be_a_standalone_token(void) {
    /* Keys that merely contain "seed" are not the seed key. */
    RG_CHECK_EQ_INT(parse("{\"xseed\": \"deadbeef\"}"), RG_RUN_SEED_DEFAULT);
    RG_CHECK_EQ_INT(parse("{\"seedish\": \"deadbeef\"}"), RG_RUN_SEED_DEFAULT);
    /* The key may appear after another one. */
    RG_CHECK_EQ_INT(parse("{\"other\":1,\"seed\":7}"), 7);
}

static void parse_never_reads_past_the_given_length(void) {
    /* The card is cut right at the separator, so there is no value to read. */
    static const char cut[] = "{\"seed\":123";
    RG_CHECK_EQ_INT(rg_run_seed_parse(cut, 8), RG_RUN_SEED_DEFAULT);
    /* A truncated buffer must still parse what it holds. */
    RG_CHECK_EQ_INT(rg_run_seed_parse(cut, strlen(cut)), 123);
}

static void parse_ignores_bytes_past_the_given_length(void) {
    /* Bytes beyond `len` must not influence the result, even when the buffer
     * itself is longer. */
    static const char card[] = "{\"seed\":9}\": \"DEADBEEF\"}";
    RG_CHECK_EQ_INT(rg_run_seed_parse(card, 10), 9);
}

static void oversized_input_is_bounded(void) {
    char huge[RG_RUN_SEED_PARSE_MAX + 64];
    size_t i;

    /* A card larger than the parse budget is truncated, not read whole; a seed
     * inside the budget is still found, and the tail is simply never touched. */
    memcpy(huge, "{\"seed\":1234} ", 14);
    for (i = 14; i < sizeof(huge); i++) {
        huge[i] = ' ';
    }
    RG_CHECK_EQ_INT(rg_run_seed_parse(huge, sizeof(huge)), 1234);

    /* With no seed in the first 256 bytes the parse falls back to the default. */
    memset(huge, 'a', sizeof(huge));
    RG_CHECK_EQ_INT(rg_run_seed_parse(huge, sizeof(huge)), RG_RUN_SEED_DEFAULT);
}

static void format_emits_canonical_hex(void) {
    char text[RG_RUN_SEED_HEX_MAX];

    RG_CHECK_EQ_INT(rg_run_seed_format(text, sizeof(text), UINT64_C(0x524156454E465245)),
                    18);
    RG_CHECK_STR_EQ(text, "0x524156454e465245");

    RG_CHECK_EQ_INT(rg_run_seed_format(text, sizeof(text), 0), 18);
    RG_CHECK_STR_EQ(text, "0x0000000000000000");

    RG_CHECK_EQ_INT(rg_run_seed_format(text, sizeof(text), UINT64_MAX), 18);
    RG_CHECK_STR_EQ(text, "0xffffffffffffffff");
}

static void format_truncates_safely(void) {
    char text[8];

    /* snprintf semantics: the return value reports the full length. */
    RG_CHECK_EQ_INT(rg_run_seed_format(text, sizeof(text), UINT64_C(0x524156454E465245)), 18);
    RG_CHECK_STR_EQ(text, "0x52415");
    RG_CHECK_EQ_INT(text[7], '\0');

    RG_CHECK_EQ_INT(rg_run_seed_format(NULL, 0, 1), 0);
    RG_CHECK_EQ_INT(rg_run_seed_format(text, 0, 1), 0);
}

/* A round trip must reproduce the seed exactly. */
static void format_then_parse_round_trips(void) {
    char text[RG_RUN_SEED_HEX_MAX];
    const uint64_t seeds[] = {0, 1, RG_RUN_SEED_DEFAULT, UINT64_MAX, UINT64_C(0xDEADBEEF)};
    size_t i;

    for (i = 0; i < sizeof(seeds) / sizeof(seeds[0]); i++) {
        char card[64];

        rg_run_seed_format(text, sizeof(text), seeds[i]);
        (void)snprintf(card, sizeof(card), "{\"seed\":\"%s\"}", text);
        RG_CHECK_EQ_INT(parse(card), seeds[i]);
    }
}

int main(void) {
    RG_RUN(default_when_input_is_absent);
    RG_RUN(default_when_key_is_missing);
    RG_RUN(parses_json_decimal);
    RG_RUN(parses_hex_with_prefix);
    RG_RUN(parses_bare_hex);
    RG_RUN(parses_full_width_seed);
    RG_RUN(tolerates_json_marker_and_whitespace);
    RG_RUN(tolerates_json_framing_after_value);
    RG_RUN(parses_plain_key_value_line);
    RG_RUN(rejects_malformed_values);
    RG_RUN(key_must_be_a_standalone_token);
    RG_RUN(parse_never_reads_past_the_given_length);
    RG_RUN(parse_ignores_bytes_past_the_given_length);
    RG_RUN(oversized_input_is_bounded);
    RG_RUN(format_emits_canonical_hex);
    RG_RUN(format_truncates_safely);
    RG_RUN(format_then_parse_round_trips);
    return rg_test_report();
}
