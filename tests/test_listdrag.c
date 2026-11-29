/* Drag-to-scroll and tap-on-release for a list (core/src/listdrag.c). */
#include "arcade/listdrag.h"
#include "arcade_test.h"

#define ROW_H 36.0f
#define MAX_FIRST 8 /* 18 rows, 10 on screen */

static ListDrag d;
static int first;

static void setup(void) {
    list_drag_init(&d);
    first = 0;
}

/* One frame of a pointer; the row under it is derived from y like the hub does (list top at y = 100). */
static ListDragOut frame(bool down, bool inside, float y) {
    int row = (inside && y >= 100.0f) ? first + (int)((y - 100.0f) / ROW_H) : -1;
    ListDragOut o = list_drag_step(&d, down, inside, y, row, first, MAX_FIRST, ROW_H, LIST_DRAG_SLOP);
    first = o.first;
    return o;
}

static void test_a_tap_launches_on_release_not_on_press(void) {
    setup();
    ListDragOut o = frame(true, true, 200.0f); /* landed on a row */
    CHECK_EQ_INT(o.tapped_row, -1);            /* nothing yet: the finger is still down */
    o = frame(true, true, 201.0f);
    CHECK_EQ_INT(o.tapped_row, -1);
    CHECK(!o.dragging);
    o = frame(false, true, 201.0f); /* lifted over the same row */
    CHECK_EQ_INT(o.tapped_row, (200 - 100) / 36);
    o = frame(false, true, 201.0f); /* and only once */
    CHECK_EQ_INT(o.tapped_row, -1);
}

static void test_a_drag_scrolls_and_is_no_tap(void) {
    setup();
    frame(true, true, 400.0f);
    ListDragOut o = frame(true, true, 400.0f - ROW_H); /* one row up: the list shows the next row */
    CHECK(o.dragging);
    CHECK_EQ_INT(o.first, 1);
    o = frame(true, true, 400.0f - 3 * ROW_H);
    CHECK_EQ_INT(o.first, 3);
    o = frame(false, true, 400.0f - 3 * ROW_H); /* lifting after a drag opens nothing */
    CHECK_EQ_INT(o.tapped_row, -1);
    CHECK(!o.dragging);
    CHECK_EQ_INT(first, 3); /* the list stays where it was left */
}

static void test_dragging_down_goes_back_and_it_is_clamped(void) {
    setup();
    first = 5;
    frame(true, true, 200.0f);
    frame(true, true, 200.0f + 3 * ROW_H);
    CHECK_EQ_INT(first, 2);
    frame(true, true, 200.0f + 20 * ROW_H); /* far past the top */
    CHECK_EQ_INT(first, 0);
    frame(true, true, 200.0f - 30 * ROW_H); /* and far past the bottom */
    CHECK_EQ_INT(first, MAX_FIRST);
    frame(false, true, 200.0f - 30 * ROW_H);
}

static void test_the_list_follows_the_finger_both_ways(void) {
    setup();
    frame(true, true, 300.0f);
    frame(true, true, 300.0f - 4 * ROW_H);
    CHECK_EQ_INT(first, 4);
    frame(true, true, 300.0f - 2 * ROW_H); /* the finger comes back: so does the list, from the same anchor */
    CHECK_EQ_INT(first, 2);
    frame(true, true, 300.0f);
    CHECK_EQ_INT(first, 0);
}

static void test_a_wobble_inside_the_slop_is_still_a_tap(void) {
    setup();
    frame(true, true, 250.0f);
    ListDragOut o = frame(true, true, 250.0f + LIST_DRAG_SLOP - 1.0f);
    CHECK(!o.dragging);
    CHECK_EQ_INT(first, 0);
    o = frame(false, true, 250.0f + LIST_DRAG_SLOP - 1.0f);
    CHECK_EQ_INT(o.tapped_row, (int)((250.0f + LIST_DRAG_SLOP - 1.0f - 100.0f) / ROW_H));
}

static void test_a_small_drag_does_not_move_a_row_yet_but_cancels_the_tap(void) {
    setup();
    frame(true, true, 250.0f);
    ListDragOut o = frame(true, true, 250.0f - LIST_DRAG_SLOP - 2.0f); /* past the slop, under half a row */
    CHECK(o.dragging);
    CHECK_EQ_INT(first, 0); /* rows move in whole steps */
    o = frame(false, true, 250.0f - LIST_DRAG_SLOP - 2.0f);
    CHECK_EQ_INT(o.tapped_row, -1);
}

static void test_a_press_that_slides_to_another_row_is_no_tap(void) {
    setup();
    frame(true, true, 150.0f);
    /* slide down by 1.2 rows - past the slop, so it drags (and the list is already at the top) */
    frame(true, true, 150.0f + 1.2f * ROW_H);
    ListDragOut o = frame(false, true, 150.0f + 1.2f * ROW_H);
    CHECK_EQ_INT(o.tapped_row, -1);
}

static void test_a_press_outside_the_list_is_ignored(void) {
    setup();
    frame(true, false, 150.0f);                            /* landed on the background */
    ListDragOut o = frame(true, true, 150.0f - 3 * ROW_H); /* then slid onto the list */
    CHECK(!o.dragging);
    CHECK_EQ_INT(first, 0);
    o = frame(false, true, 150.0f - 3 * ROW_H);
    CHECK_EQ_INT(o.tapped_row, -1);
}

static void test_a_new_press_after_a_drag_starts_clean(void) {
    setup();
    frame(true, true, 400.0f);
    frame(true, true, 400.0f - 2 * ROW_H);
    frame(false, true, 400.0f - 2 * ROW_H);
    CHECK_EQ_INT(first, 2);
    frame(true, true, 300.0f); /* press again: anchored at the list as it is now */
    ListDragOut o = frame(true, true, 300.0f - ROW_H);
    CHECK_EQ_INT(o.first, 3);
    o = frame(false, true, 300.0f - ROW_H);
    CHECK_EQ_INT(o.tapped_row, -1);
    frame(true, true, 300.0f);
    o = frame(false, true, 300.0f);
    CHECK_EQ_INT(o.tapped_row, first + (300 - 100) / 36); /* an ordinary tap works again */
}

static void test_a_list_that_fits_never_scrolls(void) {
    setup();
    ListDragOut o;
    frame(true, true, 300.0f);
    o = list_drag_step(&d, true, true, 100.0f, 0, 0, 0, ROW_H, LIST_DRAG_SLOP); /* max_first = 0 */
    CHECK_EQ_INT(o.first, 0);
    CHECK(o.dragging); /* still a drag: it must not open a row either */
    o = list_drag_step(&d, false, true, 100.0f, 0, 0, 0, ROW_H, LIST_DRAG_SLOP);
    CHECK_EQ_INT(o.tapped_row, -1);
}

static void test_a_tap_that_lifts_off_the_list_is_no_tap(void) {
    setup();
    frame(true, true, 200.0f);
    ListDragOut o = frame(false, false, 200.0f); /* the lift is reported outside the list: row -1 */
    CHECK_EQ_INT(o.tapped_row, -1);
}

int main(void) {
    RUN(test_a_tap_launches_on_release_not_on_press);
    RUN(test_a_drag_scrolls_and_is_no_tap);
    RUN(test_dragging_down_goes_back_and_it_is_clamped);
    RUN(test_the_list_follows_the_finger_both_ways);
    RUN(test_a_wobble_inside_the_slop_is_still_a_tap);
    RUN(test_a_small_drag_does_not_move_a_row_yet_but_cancels_the_tap);
    RUN(test_a_press_that_slides_to_another_row_is_no_tap);
    RUN(test_a_press_outside_the_list_is_ignored);
    RUN(test_a_new_press_after_a_drag_starts_clean);
    RUN(test_a_list_that_fits_never_scrolls);
    RUN(test_a_tap_that_lifts_off_the_list_is_no_tap);
    return TEST_SUMMARY();
}
