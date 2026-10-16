#ifndef RG_CSV_H
#define RG_CSV_H

#include <stdbool.h>
#include <stddef.h>

#define RG_CSV_MAX_ROWS 64
#define RG_CSV_MAX_COLS 32

typedef struct {
    const char *cells[RG_CSV_MAX_COLS];
    int col_count;
} rg_csv_row_t;

typedef struct {
    char *raw_buffer;
    rg_csv_row_t rows[RG_CSV_MAX_ROWS];
    int row_count;
} rg_csv_table_t;

void rg_csv_table_init(rg_csv_table_t *table);
void rg_csv_table_free(rg_csv_table_t *table);

bool rg_csv_parse_string(rg_csv_table_t *table, const char *csv_text);
bool rg_csv_parse_file(rg_csv_table_t *table, const char *filepath);

const char *rg_csv_get(const rg_csv_table_t *table, int row_idx, int col_idx);
int rg_csv_get_int(const rg_csv_table_t *table, int row_idx, int col_idx, int default_val);
double rg_csv_get_double(const rg_csv_table_t *table, int row_idx, int col_idx, double default_val);

#endif /* RG_CSV_H */
