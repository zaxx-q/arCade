/* Drag-to-scroll for a list of rows, and "a tap counts when the finger lifts". Pure C99: no raylib in this
 * file.
 *
 * A mouse can hover and click; a finger can only touch. On a phone the same press is either the start of a
 * tap ("open this row") or the start of a drag ("move the list"), and nothing tells which until the finger
 * has either moved or lifted. So a row must not react when the finger lands. This module follows one press:
 *
 *   - the press lands inside the list: it is a candidate tap on the row under it;
 *   - it moves more than `slop` design units away from where it landed: it is a drag, no longer a tap. The
 *     list then follows the finger: it moves one row for every `row_h` units the finger travels (the row
 *     under the finger stays under the finger), clamped to the first and last position of the list;
 *   - it lifts without having become a drag, over the row it landed on: that row was tapped.
 *
 * The caller owns the list (which row is first, how many rows there are); it asks this module once per frame
 * and applies the answer. The mouse works the same way, so one code path serves the desktop and the phone
 * (raylib turns the first finger into the mouse).
 */
#ifndef ARCADE_LISTDRAG_H
#define ARCADE_LISTDRAG_H

#include "arcade/common.h"

/* design units a press may wander and still be a tap (about a finger's wobble) */
#define LIST_DRAG_SLOP 12.0f

typedef struct ListDrag {
    bool was_down;   /* the pointer was down in the previous frame */
    bool active;     /* a press that landed inside the list is still down */
    bool dragging;   /* it moved past the slop: it scrolls the list and can no longer be a tap */
    float start_y;   /* where the press landed */
    int start_first; /* the list's first row when it landed */
    int press_row;   /* the row under the press, -1 for none */
} ListDrag;

typedef struct ListDragOut {
    int first;     /* the list's first row after this frame (equal to the one passed in when nothing moved) */
    bool dragging; /* a drag is under way: show the row under the finger, never launch */
    int tapped_row; /* >= 0 on the one frame where a tap ends on that row, else -1 */
} ListDragOut;

void list_drag_init(ListDrag *d);

/* One frame. `down`: the button or finger is down now. `inside`: the pointer is inside the list's area (only
 * matters on the frame a press lands: a press that lands outside is ignored until it lifts). `y`: the
 * pointer's vertical position. `row`: the row under the pointer, -1 for none. `first` / `max_first`: the
 * list's first row now and the largest value it may have. `row_h`: one row's height, `slop`: see above. */
ListDragOut list_drag_step(ListDrag *d, bool down, bool inside, float y, int row, int first, int max_first,
                           float row_h, float slop);

#endif /* ARCADE_LISTDRAG_H */
