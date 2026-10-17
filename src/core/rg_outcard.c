#include "core/rg_outcard.h"

#include <stdio.h>

#include "core/rg_run_seed.h"
#include "core/rg_version.h"

/*
 * A bounded append sink. Every write goes through it, so the card can never
 * overrun the caller's buffer and is always left NUL-terminated.
 */
typedef struct {
    char *buf;
    size_t size; /* capacity, terminator included */
    size_t used; /* bytes written so far, terminator excluded */
} rg_outcard_sink_t;

static void rg_outcard_append(rg_outcard_sink_t *sink, const char *text) {
    size_t room;

    if (text == NULL || sink->used + 1 >= sink->size) {
        return;
    }
    room = sink->size - sink->used - 1;
    while (*text != '\0' && room > 0) {
        sink->buf[sink->used++] = *text++;
        room--;
    }
    sink->buf[sink->used] = '\0';
}

static void rg_outcard_append_int(rg_outcard_sink_t *sink, long long value) {
    char text[24];

    (void)snprintf(text, sizeof(text), "%lld", value);
    rg_outcard_append(sink, text);
}

/* Emits `text` as a JSON string literal; NULL becomes a bare `null`. */
static void rg_outcard_append_string(rg_outcard_sink_t *sink, const char *text) {
    if (text == NULL) {
        rg_outcard_append(sink, "null");
        return;
    }
    rg_outcard_append(sink, "\"");
    for (; *text != '\0'; text++) {
        char one[2] = {*text, '\0'};

        if (*text == '"' || *text == '\\') {
            char escape[3] = {'\\', *text, '\0'};

            rg_outcard_append(sink, escape);
        } else if ((unsigned char)*text < 0x20u) {
            /* Control characters would break the JSON framing. */
            char escape[8];

            (void)snprintf(escape, sizeof(escape), "\\u%04x", (unsigned)(unsigned char)*text);
            rg_outcard_append(sink, escape);
        } else {
            rg_outcard_append(sink, one);
        }
    }
    rg_outcard_append(sink, "\"");
}

static void rg_outcard_append_id_list(rg_outcard_sink_t *sink, const char *const *ids, int count) {
    int i;

    rg_outcard_append(sink, "[");
    for (i = 0; ids != NULL && i < count && i < RG_OUTCARD_BUILD_MAX; i++) {
        if (i > 0) {
            rg_outcard_append(sink, ",");
        }
        rg_outcard_append_string(sink, ids[i]);
    }
    rg_outcard_append(sink, "]");
}

static const char *rg_outcard_result_string(rg_outcard_result_t result) {
    switch (result) {
    case RG_OUTCARD_RESULT_VICTORY:
        return "victory";
    case RG_OUTCARD_RESULT_DEFEAT:
        return "defeat";
    case RG_OUTCARD_RESULT_ONGOING:
    default:
        return "ongoing";
    }
}

static void rg_outcard_append_run(rg_outcard_sink_t *sink, const rg_outcard_run_t *run) {
    char seed_text[RG_RUN_SEED_HEX_MAX];

    rg_outcard_append(sink, ",\"run\":{\"seed\":");
    rg_outcard_append_string(
        sink, (rg_run_seed_format(seed_text, sizeof(seed_text), run->seed) > 0) ? seed_text : NULL);
    rg_outcard_append(sink, ",\"class\":");
    rg_outcard_append_string(sink, run->class_name);
    rg_outcard_append(sink, ",\"race\":");
    rg_outcard_append_string(sink, run->race_id);
    rg_outcard_append(sink, ",\"final_round\":");
    rg_outcard_append_int(sink, run->final_round);
    rg_outcard_append(sink, ",\"result\":");
    rg_outcard_append_string(sink, rg_outcard_result_string(run->result));
    rg_outcard_append(sink, "}");
}

static void rg_outcard_append_build(rg_outcard_sink_t *sink, const rg_outcard_build_t *build) {
    rg_outcard_append(sink, ",\"build\":{\"skills\":");
    rg_outcard_append_id_list(sink, build->skill_ids, build->skill_count);
    rg_outcard_append(sink, ",\"equipment\":");
    rg_outcard_append_id_list(sink, build->equipment_ids, build->equipment_count);
    rg_outcard_append(sink, "}");
}

size_t rg_outcard_write(char *buf, size_t buf_size, int phase, uint64_t frames, int screen,
                        const rg_outcard_run_t *run, const rg_outcard_build_t *build) {
    rg_outcard_sink_t sink;

    if (buf == NULL || buf_size == 0) {
        return 0;
    }
    sink.buf = buf;
    sink.size = buf_size;
    sink.used = 0;
    buf[0] = '\0';

    rg_outcard_append(&sink, "JSON{\"game\":");
    rg_outcard_append_string(&sink, RG_GAME_NAME);
    rg_outcard_append(&sink, ",\"version\":");
    rg_outcard_append_string(&sink, rg_version_string());
    rg_outcard_append(&sink, ",\"phase\":");
    rg_outcard_append_int(&sink, phase);
    rg_outcard_append(&sink, ",\"frames\":");
    rg_outcard_append_int(&sink, (long long)frames);
    rg_outcard_append(&sink, ",\"screen\":");
    rg_outcard_append_int(&sink, screen);

    if (run != NULL && run->run_active) {
        rg_outcard_append_run(&sink, run);
    }
    if (build != NULL) {
        rg_outcard_append_build(&sink, build);
    }

    rg_outcard_append(&sink, "}");
    return sink.used;
}
