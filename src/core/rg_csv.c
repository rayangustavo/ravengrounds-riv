#include "core/rg_csv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rg_csv_table_init(rg_csv_table_t *table) {
    if (!table) {
        return;
    }
    table->raw_buffer = NULL;
    table->row_count = 0;
    for (int i = 0; i < RG_CSV_MAX_ROWS; i++) {
        table->rows[i].col_count = 0;
        for (int j = 0; j < RG_CSV_MAX_COLS; j++) {
            table->rows[i].cells[j] = NULL;
        }
    }
}

void rg_csv_table_free(rg_csv_table_t *table) {
    if (!table) {
        return;
    }
    if (table->raw_buffer) {
        free(table->raw_buffer);
        table->raw_buffer = NULL;
    }
    table->row_count = 0;
    for (int i = 0; i < RG_CSV_MAX_ROWS; i++) {
        table->rows[i].col_count = 0;
        for (int j = 0; j < RG_CSV_MAX_COLS; j++) {
            table->rows[i].cells[j] = NULL;
        }
    }
}

static void trim_trailing_whitespace(char *str) {
    if (!str) {
        return;
    }
    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\r')) {
        str[len - 1] = '\0';
        len--;
    }
}

static char *skip_leading_whitespace(char *str) {
    while (*str == ' ' || *str == '\t' || *str == '\r') {
        str++;
    }
    return str;
}

static bool parse_in_place(rg_csv_table_t *table) {
    char *p = table->raw_buffer;
    if (!p) {
        return false;
    }

    table->row_count = 0;

    while (*p && table->row_count < RG_CSV_MAX_ROWS) {
        char *line_start = p;
        while (*p && *p != '\n') {
            p++;
        }
        if (*p == '\n') {
            *p = '\0';
            p++;
        }

        line_start = skip_leading_whitespace(line_start);
        trim_trailing_whitespace(line_start);

        if (*line_start == '\0' || *line_start == '#') {
            continue;
        }

        rg_csv_row_t *row = &table->rows[table->row_count];
        row->col_count = 0;

        char *field = line_start;
        bool has_more = true;
        while (has_more && row->col_count < RG_CSV_MAX_COLS) {
            char *next = strchr(field, ',');
            if (next) {
                *next = '\0';
                has_more = true;
            } else {
                has_more = false;
            }

            char *trimmed = skip_leading_whitespace(field);
            trim_trailing_whitespace(trimmed);
            row->cells[row->col_count++] = trimmed;

            if (next) {
                field = next + 1;
            }
        }

        table->row_count++;
    }
    return true;
}

bool rg_csv_parse_string(rg_csv_table_t *table, const char *csv_text) {
    if (!table || !csv_text) {
        return false;
    }
    rg_csv_table_free(table);

    size_t len = strlen(csv_text);
    table->raw_buffer = (char *)malloc(len + 1);
    if (!table->raw_buffer) {
        return false;
    }

    memcpy(table->raw_buffer, csv_text, len + 1);
    return parse_in_place(table);
}

bool rg_csv_parse_file(rg_csv_table_t *table, const char *filepath) {
    if (!table || !filepath) {
        return false;
    }
    rg_csv_table_free(table);

    FILE *f = fopen(filepath, "rb");
    if (!f) {
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return false;
    }
    rewind(f);

    table->raw_buffer = (char *)malloc((size_t)size + 1);
    if (!table->raw_buffer) {
        fclose(f);
        return false;
    }

    size_t read_bytes = fread(table->raw_buffer, 1, (size_t)size, f);
    fclose(f);
    table->raw_buffer[read_bytes] = '\0';

    return parse_in_place(table);
}

const char *rg_csv_get(const rg_csv_table_t *table, int row_idx, int col_idx) {
    if (!table || row_idx < 0 || row_idx >= table->row_count) {
        return NULL;
    }
    const rg_csv_row_t *row = &table->rows[row_idx];
    if (col_idx < 0 || col_idx >= row->col_count) {
        return NULL;
    }
    return row->cells[col_idx];
}

int rg_csv_get_int(const rg_csv_table_t *table, int row_idx, int col_idx, int default_val) {
    const char *val = rg_csv_get(table, row_idx, col_idx);
    if (!val || *val == '\0') {
        return default_val;
    }
    char *endptr = NULL;
    long result = strtol(val, &endptr, 10);
    return (endptr != val) ? (int)result : default_val;
}

double rg_csv_get_double(const rg_csv_table_t *table, int row_idx, int col_idx,
                         double default_val) {
    const char *val = rg_csv_get(table, row_idx, col_idx);
    if (!val || *val == '\0') {
        return default_val;
    }
    char *endptr = NULL;
    double result = strtod(val, &endptr);
    return (endptr != val) ? result : default_val;
}