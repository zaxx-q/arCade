#include "arcade/listdrag.h"

#include <math.h>

void list_drag_init(ListDrag *d) {
    d->was_down = false;
    d->active = false;
    d->dragging = false;
    d->start_y = 0.0f;
    d->start_first = 0;
    d->press_row = -1;
}

ListDragOut list_drag_step(ListDrag *d, bool down, bool inside, float y, int row, int first, int max_first,
                           float row_h, float slop) {
    ListDragOut out = {first, false, -1};
    if (max_first < 0)
        max_first = 0;

    if (down && !d->was_down) {
        /* the finger just landed: remember where, and on which row (nothing happens yet) */
        d->active = inside;
        d->dragging = false;
        d->start_y = y;
        d->start_first = first;
        d->press_row = inside ? row : -1;
    } else if (down && d->active) {
        if (!d->dragging && fabsf(y - d->start_y) >= slop)
            d->dragging = true;
        if (d->dragging && row_h > 0.0f) {
            /* dragging up (y gets smaller) shows later rows; a row's height of travel is one row */
            int rows = (int)floorf((d->start_y - y) / row_h + 0.5f);
            out.first = arc_clampi(d->start_first + rows, 0, max_first);
        }
    } else if (!down && d->was_down) {
        /* the finger lifted: a press that never became a drag, ending on the row it started on, is a tap */
        if (d->active && !d->dragging && d->press_row >= 0 && row == d->press_row)
            out.tapped_row = row;
        d->active = false;
        d->dragging = false;
    }

    out.dragging = d->active && d->dragging;
    d->was_down = down;
    return out;
}
