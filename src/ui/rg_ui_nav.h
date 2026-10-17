#ifndef RG_UI_NAV_H
#define RG_UI_NAV_H

#include "ui/rg_ui.h"

/*
 * Cursor navigation helpers for the list- and grid-based screens. Pure integer
 * logic, no libriv: see src/ui/rg_ui.h for why.
 */

/* Moves `*index` by `delta` within `[0, count)`, clamping at the ends. A
 * non-positive `count` leaves the index at 0. */
void rg_ui_nav_move(int *index, int delta, int count);

/* Like rg_ui_nav_move, but wraps around the ends. A count of 1 keeps the index
 * at 0; a non-positive count leaves the index at 0. */
void rg_ui_nav_wrap(int *index, int delta, int count);

/* A 2D selection cursor over a `cols` x `rows` grid. */
typedef struct {
    int x;
    int y;
} rg_ui_cursor_t;

/* Moves the cursor by (dx, dy), clamping each axis into the grid. Non-positive
 * dimensions clamp that axis to 0. */
void rg_ui_nav_grid(rg_ui_cursor_t *cursor, int dx, int dy, int cols, int rows);

#endif /* RG_UI_NAV_H */
