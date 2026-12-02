/* The hub's fly-the-city state (core/src/hubfly.c). */
#include "arcade/hubfly.h"
#include "arcade_test.h"

#define SLOP 8.0f

static void test_a_press_on_the_background_hides_the_menu(void) {
    HubFly f;
    hubfly_init(&f);
    CHECK(!f.flying && !f.starter && !f.locked);
    CHECK(!hubfly_menu_frame(&f, false, false, true, 600.0f, 300.0f)); /* hovering is nothing */
    CHECK(!hubfly_menu_frame(&f, true, true, false, 600.0f, 300.0f));  /* a press on the list is not ours */
    CHECK(!f.flying);
    CHECK(hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f));
    CHECK(f.flying && f.starter);
    CHECK(!hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f)); /* once: already flying */
}

static void test_the_starting_click_is_not_a_look_drag_until_it_moves_or_lifts(void) {
    HubFly f;
    hubfly_init(&f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f);
    CHECK(hubfly_flight_frame(&f, true, 600.0f, 300.0f, SLOP));  /* still the click that hid the menu */
    CHECK(hubfly_flight_frame(&f, true, 604.0f, 303.0f, SLOP));  /* a wobble */
    CHECK(!hubfly_flight_frame(&f, true, 640.0f, 300.0f, SLOP)); /* dragged away: the player's */
    CHECK(!hubfly_flight_frame(&f, true, 600.0f, 300.0f, SLOP)); /* ... for good, even back at the start */

    hubfly_init(&f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f);
    CHECK(!hubfly_flight_frame(&f, false, 600.0f, 300.0f, SLOP)); /* lifted: the next press is the player's */
    CHECK(!hubfly_flight_frame(&f, true, 600.0f, 300.0f, SLOP));
}

static void test_back_gives_the_menu_back_and_the_same_press_cannot_hide_it_again(void) {
    /* The bug: on a phone the tap on Back is a press in the frame the menu returns. */
    HubFly f;
    hubfly_init(&f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f);
    hubfly_flight_frame(&f, false, 0.0f, 0.0f, SLOP);
    hubfly_leave(&f, true); /* Esc arrives while the finger that asked for it is down */
    CHECK(!f.flying);
    CHECK(!hubfly_menu_frame(&f, true, true, true, 60.0f, 670.0f)); /* the same frame's press: no */
    CHECK(!f.flying);
    CHECK(!hubfly_menu_frame(&f, false, true, true, 60.0f, 670.0f)); /* the finger stays: still no */
    CHECK(!f.flying);
    CHECK(!hubfly_menu_frame(&f, false, false, true, 60.0f, 670.0f)); /* lifted: the lock is gone */
    CHECK(!f.locked);
    CHECK(hubfly_menu_frame(&f, true, true, true, 640.0f, 300.0f)); /* a new tap flies again */
    CHECK(f.flying);
}

static void test_back_by_key_leaves_no_lock(void) {
    HubFly f;
    hubfly_init(&f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f);
    hubfly_leave(&f, false); /* Esc on a keyboard, nothing down */
    CHECK(!f.flying && !f.starter && !f.locked);
    CHECK(hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f));
}

static void test_leaving_mid_click_drops_the_starter(void) {
    HubFly f;
    hubfly_init(&f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f);
    hubfly_leave(&f, true);
    CHECK(!f.starter);
    hubfly_menu_frame(&f, false, false, true, 0.0f, 0.0f);
    hubfly_menu_frame(&f, true, true, true, 600.0f, 300.0f); /* flying again... */
    CHECK(f.starter);
    CHECK(f.x == 600.0f && f.y == 300.0f); /* ... from where this press landed */
}

int main(void) {
    RUN(test_a_press_on_the_background_hides_the_menu);
    RUN(test_the_starting_click_is_not_a_look_drag_until_it_moves_or_lifts);
    RUN(test_back_gives_the_menu_back_and_the_same_press_cannot_hide_it_again);
    RUN(test_back_by_key_leaves_no_lock);
    RUN(test_leaving_mid_click_drops_the_starter);
    return TEST_SUMMARY();
}
