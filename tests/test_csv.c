#include <string.h>

#include "core/rg_csv.h"
#include "tests/rg_test.h"

static void test_csv_basic_parsing(void) {
    const char *data = "a,b,c\n#comment\n4, 5 , 6 \n";
    rg_csv_table_t table;
    rg_csv_table_init(&table);

    bool ok = rg_csv_parse_string(&table, data);
    RG_CHECK(ok);
    RG_CHECK_EQ_INT(table.row_count, 2);

    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 0), "a");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 1), "b");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 2), "c");

    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 0), "4");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 1), "5");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 2), "6");

    RG_CHECK_EQ_INT(rg_csv_get_int(&table, 1, 0, 0), 4);
    RG_CHECK_EQ_INT(rg_csv_get_int(&table, 1, 1, 0), 5);
    RG_CHECK_EQ_INT(rg_csv_get_int(&table, 1, 2, 0), 6);

    rg_csv_table_free(&table);
}

static void test_csv_empty_fields_and_crlf(void) {
    const char *data = "-1,Empty,0.0,,1\r\n\r\n#comment line\r\n2, ,3\r\n";
    rg_csv_table_t table;
    rg_csv_table_init(&table);

    bool ok = rg_csv_parse_string(&table, data);
    RG_CHECK(ok);
    RG_CHECK_EQ_INT(table.row_count, 2);

    RG_CHECK_EQ_INT(table.rows[0].col_count, 5);
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 0), "-1");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 1), "Empty");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 2), "0.0");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 3), "");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 4), "1");

    RG_CHECK_EQ_INT(table.rows[1].col_count, 3);
    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 0), "2");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 1), "");
    RG_CHECK_STR_EQ(rg_csv_get(&table, 1, 2), "3");

    rg_csv_table_free(&table);
}

static void test_csv_file_read(void) {
    rg_csv_table_t table;
    rg_csv_table_init(&table);

    bool ok = rg_csv_parse_file(&table, "assets/data/classes.csv");
    if (!ok) {
        // Fallback relative to tests/ dir if run from tests/
        ok = rg_csv_parse_file(&table, "../assets/data/classes.csv");
    }
    RG_CHECK(ok);
    RG_CHECK_EQ_INT(table.row_count, 8);
    RG_CHECK_STR_EQ(rg_csv_get(&table, 0, 1), "Warrior");

    rg_csv_table_free(&table);
}

int main(void) {
    RG_RUN(test_csv_basic_parsing);
    RG_RUN(test_csv_empty_fields_and_crlf);
    RG_RUN(test_csv_file_read);
    return rg_test_report();
}