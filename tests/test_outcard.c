#include <stdint.h>
#include <string.h>

#include "core/rg_outcard.h"
#include "tests/rg_test.h"

#define TEST_FRAMES 120
#define TEST_SCREEN 2

/* The minimal card, before any run is active: only the identity fields. */
static void minimal_card_before_a_run(void) {
    char buf[256];
    size_t len = rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, NULL, NULL);

    RG_CHECK_EQ_INT(len, strlen(buf));
    RG_CHECK_STR_EQ(buf,
                    "JSON{\"game\":\"ravengrounds\",\"version\":\"0.1.0\",\"phase\":5,"
                    "\"frames\":120,\"screen\":2}");
}

/* An inactive run (even a non-NULL one) omits the `run` section, and a NULL
 * build omits the `build` section; the caller owns that policy. */
static void inactive_run_omits_its_section(void) {
    char buf[256];
    rg_outcard_run_t run;

    memset(&run, 0, sizeof(run));
    run.final_round = 3;
    run.result = RG_OUTCARD_RESULT_DEFEAT;

    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"run\"") == NULL);
    RG_CHECK(strstr(buf, "\"build\"") == NULL);
    RG_CHECK_EQ_INT(buf[strlen(buf) - 1], '}');

    /* The sections are independent: a build is emitted whenever supplied. */
    {
        rg_outcard_build_t build;

        memset(&build, 0, sizeof(build));
        (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, NULL, &build);
        RG_CHECK(strstr(buf, "\"run\"") == NULL);
        RG_CHECK(strstr(buf, "\"build\":{\"skills\":[],\"equipment\":[]}") != NULL);
    }
}

static rg_outcard_run_t active_run(void) {
    rg_outcard_run_t run;

    memset(&run, 0, sizeof(run));
    run.run_active = true;
    run.seed = UINT64_C(0x524156454E465245);
    run.class_name = "Novice";
    run.race_id = "human";
    run.final_round = 12;
    run.result = RG_OUTCARD_RESULT_VICTORY;
    return run;
}

static void run_section_matches_the_adr_schema(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();

    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK_STR_EQ(buf,
                    "JSON{\"game\":\"ravengrounds\",\"version\":\"0.1.0\",\"phase\":5,"
                    "\"frames\":120,\"screen\":2,"
                    "\"run\":{\"seed\":\"0x524156454e465245\",\"class\":\"Novice\","
                    "\"race\":\"human\",\"final_round\":12,\"result\":\"victory\"}}");
}

/* A Novice has no class yet, so the card reports a JSON null. */
static void missing_class_is_null(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();

    run.class_name = NULL;
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"class\":null") != NULL);

    run.race_id = NULL;
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"race\":null") != NULL);
}

static void result_strings_cover_every_outcome(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();

    run.result = RG_OUTCARD_RESULT_ONGOING;
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"result\":\"ongoing\"") != NULL);

    run.result = RG_OUTCARD_RESULT_VICTORY;
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"result\":\"victory\"") != NULL);

    run.result = RG_OUTCARD_RESULT_DEFEAT;
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"result\":\"defeat\"") != NULL);
}

static void build_section_lists_equipped_ids(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();
    rg_outcard_build_t build;

    memset(&build, 0, sizeof(build));
    build.skill_ids[0] = "3";
    build.skill_ids[1] = "7";
    build.skill_count = 2;
    build.equipment_ids[0] = "Weapon:3";
    build.equipment_ids[1] = "Helmet:12";
    build.equipment_count = 2;

    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, &build);
    RG_CHECK(strstr(buf, ",\"build\":{\"skills\":[\"3\",\"7\"],"
                         "\"equipment\":[\"Weapon:3\",\"Helmet:12\"]}}") != NULL);
}

/* An empty build still emits both arrays, so consumers see a stable shape. */
static void empty_build_emits_empty_lists(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();
    rg_outcard_build_t build;

    memset(&build, 0, sizeof(build));
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, &build);
    RG_CHECK(strstr(buf, ",\"build\":{\"skills\":[],\"equipment\":[]}}") != NULL);
}

/* Ids past the cap are dropped rather than reading past the caller's arrays. */
static void build_lists_respect_the_cap(void) {
    char buf[1024];
    rg_outcard_run_t run = active_run();
    rg_outcard_build_t build;
    int i;

    memset(&build, 0, sizeof(build));
    for (i = 0; i < RG_OUTCARD_BUILD_MAX; i++) {
        build.skill_ids[i] = "1";
    }
    /* The caller lies about the count; the writer must clamp to the cap. */
    build.skill_count = RG_OUTCARD_BUILD_MAX + 4;

    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, &build);
    RG_CHECK(strstr(buf, "\"equipment\":[]}}") != NULL);
    RG_CHECK_EQ_INT(buf[strlen(buf) - 1], '}');
}

static void strings_are_json_escaped(void) {
    char buf[512];
    rg_outcard_run_t run = active_run();

    run.class_name = "Foo \"Bar\" Baz";
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"class\":\"Foo \\\"Bar\\\" Baz\"") != NULL);

    run.class_name = "back\\slash";
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"class\":\"back\\\\slash\"") != NULL);

    run.class_name = "line\nbreak";
    (void)rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);
    RG_CHECK(strstr(buf, "\"class\":\"line\\u000abreak\"") != NULL);
}

static void truncated_write_stays_terminated(void) {
    char buf[20];
    const char *prefix = "JSON{\"game\":\"raveng";
    rg_outcard_run_t run = active_run();
    size_t len;

    memset(buf, 'X', sizeof(buf));
    len = rg_outcard_write(buf, sizeof(buf), 5, TEST_FRAMES, TEST_SCREEN, &run, NULL);

    RG_CHECK(len < sizeof(buf));
    RG_CHECK_EQ_INT(len, strlen(buf));
    RG_CHECK_EQ_INT(buf[len], '\0');
    RG_CHECK_EQ_INT(len, strlen(prefix));
    RG_CHECK(strncmp(buf, prefix, strlen(prefix)) == 0);

    /* A zero-sized buffer is a no-op, not a write. */
    RG_CHECK_EQ_INT(rg_outcard_write(NULL, 16, 5, 0, 0, NULL, NULL), 0);
    RG_CHECK_EQ_INT(rg_outcard_write(buf, 0, 5, 0, 0, NULL, NULL), 0);
}

/* The card must be reproducible byte-for-byte from the same state. */
static void writing_is_deterministic(void) {
    char first[512];
    char second[512];
    rg_outcard_run_t run = active_run();
    rg_outcard_build_t build;

    memset(&build, 0, sizeof(build));
    build.skill_ids[0] = "3";
    build.skill_count = 1;

    (void)rg_outcard_write(first, sizeof(first), 5, TEST_FRAMES, TEST_SCREEN, &run, &build);
    (void)rg_outcard_write(second, sizeof(second), 5, TEST_FRAMES, TEST_SCREEN, &run, &build);
    RG_CHECK_STR_EQ(first, second);
}

int main(void) {
    RG_RUN(minimal_card_before_a_run);
    RG_RUN(inactive_run_omits_its_section);
    RG_RUN(run_section_matches_the_adr_schema);
    RG_RUN(missing_class_is_null);
    RG_RUN(result_strings_cover_every_outcome);
    RG_RUN(build_section_lists_equipped_ids);
    RG_RUN(empty_build_emits_empty_lists);
    RG_RUN(build_lists_respect_the_cap);
    RG_RUN(strings_are_json_escaped);
    RG_RUN(truncated_write_stays_terminated);
    RG_RUN(writing_is_deterministic);
    return rg_test_report();
}
