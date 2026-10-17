#ifndef RG_TEST_FIXTURE_H
#define RG_TEST_FIXTURE_H

/*
 * Minimal reader for golden parity fixtures (test-only).
 *
 * Fixtures are CSV rows (see tests/fixtures/) that can be larger than the
 * fixed-capacity `rg_csv` table, so tests stream them row by row instead.
 * Lines starting with `#` and blank lines are skipped; CRLF is tolerated.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RG_FIXTURE_MAX_CELLS 16

typedef struct {
    char *data;
    char *cursor;
} rg_fixture_t;

static bool rg_fixture_read_file(const char *path, char **out_data) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }
    char *data = (char *)malloc((size_t)size + 1);
    if (data == NULL) {
        fclose(file);
        return false;
    }
    size_t read = fread(data, 1, (size_t)size, file);
    fclose(file);
    data[read] = '\0';

    /* Normalise CRLF to LF in place. */
    char *write = data;
    for (char *read_p = data; *read_p != '\0'; read_p++) {
        if (*read_p != '\r') {
            *write++ = *read_p;
        }
    }
    *write = '\0';

    *out_data = data;
    return true;
}

/* Loads `path`, falling back to the same path prefixed with `tests/` so tests
 * work both from the repository root and from the `tests/` directory. */
static bool rg_fixture_load(rg_fixture_t *fixture, const char *path) {
    fixture->data = NULL;
    fixture->cursor = NULL;

    if (rg_fixture_read_file(path, &fixture->data)) {
        fixture->cursor = fixture->data;
        return true;
    }

    char fallback[512];
    snprintf(fallback, sizeof(fallback), "tests/%s", path);
    if (rg_fixture_read_file(fallback, &fixture->data)) {
        fixture->cursor = fixture->data;
        return true;
    }
    return false;
}

static void rg_fixture_free(rg_fixture_t *fixture) {
    free(fixture->data);
    fixture->data = NULL;
    fixture->cursor = NULL;
}

/* Returns the number of cells in the next data row, or 0 when exhausted. */
static int rg_fixture_next_row(rg_fixture_t *fixture, const char *cells[RG_FIXTURE_MAX_CELLS]) {
    while (fixture->cursor != NULL && *fixture->cursor != '\0') {
        char *line = fixture->cursor;
        char *newline = strchr(line, '\n');
        if (newline != NULL) {
            *newline = '\0';
            fixture->cursor = newline + 1;
        } else {
            fixture->cursor = line + strlen(line);
        }

        while (*line == ' ' || *line == '\t') {
            line++;
        }
        char *end = line + strlen(line);
        while (end > line && (end[-1] == ' ' || end[-1] == '\t')) {
            *--end = '\0';
        }
        if (*line == '\0' || *line == '#') {
            continue;
        }

        int count = 0;
        char *cell = line;
        while (count < RG_FIXTURE_MAX_CELLS) {
            cells[count++] = cell;
            char *comma = strchr(cell, ',');
            if (comma == NULL) {
                break;
            }
            *comma = '\0';
            cell = comma + 1;
        }
        return count;
    }
    return 0;
}

#endif /* RG_TEST_FIXTURE_H */
