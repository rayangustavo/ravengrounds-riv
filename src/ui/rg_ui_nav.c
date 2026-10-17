#include "ui/rg_ui_nav.h"

static int rg_ui_clamp(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

void rg_ui_nav_move(int *index, int delta, int count) {
    int value = *index;

    if (count <= 0) {
        *index = 0;
        return;
    }

    value += delta;
    *index = rg_ui_clamp(value, 0, count - 1);
}

void rg_ui_nav_wrap(int *index, int delta, int count) {
    int value = *index;

    if (count <= 0) {
        *index = 0;
        return;
    }
    if (count == 1) {
        *index = 0;
        return;
    }

    value = (value + delta) % count;
    if (value < 0) {
        value += count;
    }
    *index = value;
}

void rg_ui_nav_grid(rg_ui_cursor_t *cursor, int dx, int dy, int cols, int rows) {
    int max_x = (cols > 0) ? cols - 1 : 0;
    int max_y = (rows > 0) ? rows - 1 : 0;

    cursor->x = rg_ui_clamp(cursor->x + dx, 0, max_x);
    cursor->y = rg_ui_clamp(cursor->y + dy, 0, max_y);
}
