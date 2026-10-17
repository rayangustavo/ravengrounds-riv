#include "tests/rg_test.h"
#include "ui/rg_ui_nav.h"

static void move_clamps_at_the_ends(void) {
    int index = 0;

    rg_ui_nav_move(&index, -5, 5);
    RG_CHECK_EQ_INT(index, 0);

    rg_ui_nav_move(&index, 2, 5);
    RG_CHECK_EQ_INT(index, 2);

    rg_ui_nav_move(&index, 99, 5);
    RG_CHECK_EQ_INT(index, 4);

    rg_ui_nav_move(&index, -99, 5);
    RG_CHECK_EQ_INT(index, 0);
}

static void move_with_empty_count_resets_to_zero(void) {
    int index = 7;

    rg_ui_nav_move(&index, 1, 0);
    RG_CHECK_EQ_INT(index, 0);

    index = 3;
    rg_ui_nav_move(&index, 1, -4);
    RG_CHECK_EQ_INT(index, 0);
}

static void wrap_cycles_around(void) {
    int index = 0;

    rg_ui_nav_wrap(&index, -1, 5);
    RG_CHECK_EQ_INT(index, 4);

    rg_ui_nav_wrap(&index, 1, 5);
    RG_CHECK_EQ_INT(index, 0);

    rg_ui_nav_wrap(&index, 7, 5);
    RG_CHECK_EQ_INT(index, 2);

    index = 3;
    rg_ui_nav_wrap(&index, -6, 5);
    RG_CHECK_EQ_INT(index, 2);
}

static void wrap_with_single_or_empty_count(void) {
    int index = 4;

    rg_ui_nav_wrap(&index, 3, 1);
    RG_CHECK_EQ_INT(index, 0);

    index = 2;
    rg_ui_nav_wrap(&index, 1, 0);
    RG_CHECK_EQ_INT(index, 0);
}

static void grid_clamps_each_axis(void) {
    rg_ui_cursor_t cursor = {0, 0};

    rg_ui_nav_grid(&cursor, -1, -1, 5, 3);
    RG_CHECK_EQ_INT(cursor.x, 0);
    RG_CHECK_EQ_INT(cursor.y, 0);

    rg_ui_nav_grid(&cursor, 2, 5, 5, 3);
    RG_CHECK_EQ_INT(cursor.x, 2);
    RG_CHECK_EQ_INT(cursor.y, 2);

    rg_ui_nav_grid(&cursor, 99, 99, 5, 3);
    RG_CHECK_EQ_INT(cursor.x, 4);
    RG_CHECK_EQ_INT(cursor.y, 2);

    rg_ui_nav_grid(&cursor, -99, -99, 5, 3);
    RG_CHECK_EQ_INT(cursor.x, 0);
    RG_CHECK_EQ_INT(cursor.y, 0);
}

static void grid_with_empty_dimensions_collapses(void) {
    rg_ui_cursor_t cursor = {3, 3};

    rg_ui_nav_grid(&cursor, 1, 1, 0, 0);
    RG_CHECK_EQ_INT(cursor.x, 0);
    RG_CHECK_EQ_INT(cursor.y, 0);

    cursor.x = 2;
    cursor.y = -1;
    rg_ui_nav_grid(&cursor, 0, 0, -3, -3);
    RG_CHECK_EQ_INT(cursor.x, 0);
    RG_CHECK_EQ_INT(cursor.y, 0);
}

int main(void) {
    RG_RUN(move_clamps_at_the_ends);
    RG_RUN(move_with_empty_count_resets_to_zero);
    RG_RUN(wrap_cycles_around);
    RG_RUN(wrap_with_single_or_empty_count);
    RG_RUN(grid_clamps_each_axis);
    RG_RUN(grid_with_empty_dimensions_collapses);
    return rg_test_report();
}
