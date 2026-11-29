/* Touch controls (core/src/touch.c): which finger does what. */
#include "arcade/touch.h"
#include "arcade_test.h"

static TouchState st;
static TouchOut out;

static void frame(const TouchPoint *pts, int n) {
    touch_update(&st, pts, n, &out);
}

static void setup(void) {
    touch_init(&st); /* the 1280 x 720 canvas */
}

static TouchPoint at(int id, float x, float y) {
    TouchPoint p = {id, x, y};
    return p;
}

static void check_layout(TouchScheme scheme) {
    TouchLayout l;
    touch_layout_fit(&l, scheme, -160.0f, 0.0f, 1440.0f, 720.0f); /* a wider window than 16:9 */
    const TouchCircle *all[4] = {&l.stick, &l.action, &l.back, &l.keys};
    for (int i = 0; i < 4; i++) {
        CHECK(all[i]->x - all[i]->r >= -160.0f);
        CHECK(all[i]->x + all[i]->r <= 1440.0f);
        CHECK(all[i]->y - all[i]->r >= 0.0f);
        CHECK(all[i]->y + all[i]->r <= 720.0f);
        for (int j = i + 1; j < 4; j++) {
            float dx = all[i]->x - all[j]->x, dy = all[i]->y - all[j]->y, r = all[i]->r + all[j]->r;
            CHECK(dx * dx + dy * dy > r * r); /* no two controls overlap */
        }
    }
    CHECK(l.stick.x < l.action.x); /* stick on the left, action on the right */
    CHECK(l.back.x < l.keys.x);
    CHECK(l.back.y + l.back.r < l.stick.y - l.stick.r); /* back and keys sit above the stick and the action */
    CHECK(l.keys.y + l.keys.r < l.action.y - l.action.r);
    CHECK(l.back.y > 100.0f); /* the top of the screen (title bar, lives, scores) is left to the games */
}

static void test_layout_inside_window_and_apart(void) {
    check_layout(TOUCH_SCHEME_STICK);
    check_layout(TOUCH_SCHEME_LEFT_RIGHT);
}

static void test_no_fingers_means_no_input(void) {
    setup();
    frame(NULL, 0);
    CHECK(out.move_x == 0.0f && out.move_y == 0.0f);
    CHECK(!out.action && !out.action_pressed && !out.fire && !out.fire_pressed);
    CHECK(!out.back_pressed && !out.keys_pressed);
    CHECK_NEAR(out.aim_x, 640.0f, 0.01); /* the pointer starts in the middle */
    CHECK_NEAR(out.aim_y, 360.0f, 0.01);
}

static void test_stick_pushes_and_dead_zone(void) {
    setup();
    const TouchCircle s = st.layout.stick;
    TouchPoint p = at(1, s.x + s.r * 0.1f, s.y); /* inside the dead zone */
    frame(&p, 1);
    CHECK(out.move_x == 0.0f && out.move_y == 0.0f);
    CHECK(!out.fire_pressed);  /* the stick finger is not the pointer */
    p = at(1, s.x + s.r, s.y); /* full push right */
    frame(&p, 1);
    CHECK_NEAR(out.move_x, 1.0f, 0.001);
    CHECK_NEAR(out.move_y, 0.0f, 0.001);
    p = at(1, s.x, s.y - s.r * 0.5f); /* half push up */
    frame(&p, 1);
    CHECK_NEAR(out.move_y, -0.5f, 0.001);
    p = at(1, s.x + 5.0f * s.r, s.y); /* far outside the circle: clamped to 1 */
    frame(&p, 1);
    CHECK_NEAR(out.move_x, 1.0f, 0.001);
    frame(NULL, 0); /* lifted */
    CHECK(out.move_x == 0.0f && out.move_y == 0.0f);
}

static void test_stick_keeps_the_finger_that_slid_out(void) {
    setup();
    const TouchCircle s = st.layout.stick;
    TouchPoint p = at(1, s.x, s.y);
    frame(&p, 1);
    p = at(1, s.x + 600.0f, s.y - 300.0f); /* far outside the grab zone */
    frame(&p, 1);
    CHECK(out.move_x > 0.5f && out.move_y < -0.2f); /* still steering */
    CHECK(!out.fire && !out.fire_pressed);          /* and never the pointer */
}

static void test_direction_presses_are_one_shot(void) {
    setup();
    const TouchCircle s = st.layout.stick;
    TouchPoint p = at(1, s.x, s.y);
    frame(&p, 1);
    p = at(1, s.x + s.r * 0.9f, s.y);
    frame(&p, 1);
    CHECK(out.right_pressed && !out.left_pressed);
    frame(&p, 1); /* still held: no second press */
    CHECK(!out.right_pressed);
    p = at(1, s.x - s.r * 0.9f, s.y); /* swing to the left */
    frame(&p, 1);
    CHECK(out.left_pressed && !out.right_pressed);
    p = at(1, s.x, s.y + s.r * 0.9f);
    frame(&p, 1);
    CHECK(out.down_pressed && !out.up_pressed);
    p = at(1, s.x, s.y - s.r * 0.9f);
    frame(&p, 1);
    CHECK(out.up_pressed);
}

static void test_action_button_press_hold_release(void) {
    setup();
    const TouchCircle a = st.layout.action;
    TouchPoint p = at(1, a.x, a.y);
    frame(&p, 1);
    CHECK(out.action && out.action_pressed);
    CHECK(!out.fire_pressed);
    frame(&p, 1);
    CHECK(out.action && !out.action_pressed); /* held, not pressed again */
    frame(NULL, 0);
    CHECK(!out.action && !out.action_pressed);
}

static void test_back_and_keys_act_once_and_are_not_pointers(void) {
    setup();
    TouchPoint p = at(1, st.layout.back.x, st.layout.back.y);
    frame(&p, 1);
    CHECK(out.back_pressed && !out.keys_pressed && !out.fire_pressed);
    frame(&p, 1); /* the finger stays down */
    CHECK(!out.back_pressed && !out.fire);
    frame(NULL, 0);
    p = at(2, st.layout.keys.x, st.layout.keys.y);
    frame(&p, 1);
    CHECK(out.keys_pressed && !out.back_pressed && !out.fire_pressed);
}

static void test_finger_sliding_onto_a_button_does_not_press_it(void) {
    setup();
    TouchPoint p = at(1, 640.0f, 360.0f); /* lands on the playfield: the pointer */
    frame(&p, 1);
    CHECK(out.fire_pressed && out.fire);
    p = at(1, st.layout.back.x, st.layout.back.y); /* slides onto the back button */
    frame(&p, 1);
    CHECK(!out.back_pressed);
    CHECK(out.fire); /* it is still the pointer */
    CHECK_NEAR(out.aim_x, st.layout.back.x, 0.01);
}

static void test_pointer_aim_fire_and_memory(void) {
    setup();
    TouchPoint p = at(7, 300.0f, 200.0f);
    frame(&p, 1);
    CHECK(out.fire && out.fire_pressed);
    CHECK_NEAR(out.aim_x, 300.0f, 0.01);
    CHECK_NEAR(out.aim_y, 200.0f, 0.01);
    p = at(7, 310.0f, 210.0f);
    frame(&p, 1);
    CHECK(out.fire && !out.fire_pressed); /* held */
    CHECK_NEAR(out.aim_x, 310.0f, 0.01);
    frame(NULL, 0); /* lifted: the aim stays where it was */
    CHECK(!out.fire);
    CHECK_NEAR(out.aim_x, 310.0f, 0.01);
    CHECK_NEAR(out.aim_y, 210.0f, 0.01);
    p = at(8, 500.0f, 400.0f); /* a new finger is a new press */
    frame(&p, 1);
    CHECK(out.fire && out.fire_pressed);
}

static void test_two_thumbs_stick_and_pointer(void) {
    setup();
    const TouchCircle s = st.layout.stick;
    TouchPoint both[2] = {at(1, s.x + s.r, s.y), at(2, 700.0f, 300.0f)};
    frame(both, 2);
    CHECK_NEAR(out.move_x, 1.0f, 0.001);
    CHECK(out.fire && out.fire_pressed);
    CHECK_NEAR(out.aim_x, 700.0f, 0.01); /* the aim follows the second finger, not the stick finger */
    CHECK_NEAR(out.aim_y, 300.0f, 0.01);
}

static void test_a_second_pointer_finger_is_ignored(void) {
    setup();
    TouchPoint both[2] = {at(1, 400.0f, 300.0f), at(2, 900.0f, 500.0f)};
    frame(both, 2);
    CHECK_NEAR(out.aim_x, 400.0f, 0.01);
    TouchPoint one = at(2, 900.0f, 500.0f); /* the first finger is lifted */
    frame(&one, 1);
    CHECK(!out.fire); /* finger 2 landed while 1 was the pointer: it stays ignored */
    CHECK(!out.fire_pressed);
}

static void test_ids_may_be_reused_after_a_lift(void) {
    setup();
    TouchPoint p = at(0, st.layout.action.x, st.layout.action.y);
    frame(&p, 1);
    CHECK(out.action_pressed);
    frame(NULL, 0);
    p = at(0, 640.0f, 360.0f); /* the OS hands out id 0 again */
    frame(&p, 1);
    CHECK(out.fire_pressed && !out.action);
}

static void test_release_all_and_too_many_fingers(void) {
    setup();
    TouchPoint many[TOUCH_MAX_POINTS + 5];
    for (int i = 0; i < TOUCH_MAX_POINTS + 5; i++)
        many[i] = at(i, 600.0f + (float)i, 300.0f);
    frame(many, TOUCH_MAX_POINTS + 5); /* must not overflow */
    CHECK(out.fire);
    touch_release_all(&st);
    CHECK_EQ_INT(st.hold_n, 0);
}

/* ---- the left/right scheme (lane games) ---- */

static void setup_lr(void) {
    touch_init(&st);
    touch_set_scheme(&st, TOUCH_SCHEME_LEFT_RIGHT);
    touch_layout_fit(&st.layout, TOUCH_SCHEME_LEFT_RIGHT, 0.0f, 0.0f, 1280.0f, 720.0f);
}

static void test_lr_layout_is_symmetric_and_big(void) {
    setup_lr();
    const TouchLayout *l = &st.layout;
    CHECK_NEAR(l->stick.r, l->action.r, 0.001);
    CHECK(l->stick.r >= 80.0f); /* thumb-sized: these are the only controls of the game */
    CHECK_NEAR(l->stick.x, 1280.0f - l->action.x, 0.001); /* mirrored */
    CHECK_NEAR(l->stick.y, l->action.y, 0.001);
}

static void test_lr_buttons_step_once_per_tap(void) {
    setup_lr();
    const TouchCircle lb = st.layout.stick, rb = st.layout.action;
    TouchPoint p = at(1, lb.x, lb.y);
    frame(&p, 1);
    CHECK(out.left_pressed && !out.right_pressed);
    CHECK(out.move_x < -0.99f && out.move_y == 0.0f);
    CHECK(!out.action && !out.action_pressed && !out.fire && !out.fire_pressed);
    frame(&p, 1); /* held: no second step */
    CHECK(!out.left_pressed);
    CHECK(out.move_x < -0.99f);
    frame(NULL, 0);
    CHECK(!out.left_pressed && out.move_x == 0.0f);
    p = at(1, lb.x, lb.y);
    frame(&p, 1);
    CHECK(out.left_pressed); /* the next tap steps again */
    frame(NULL, 0);
    p = at(2, rb.x, rb.y);
    frame(&p, 1);
    CHECK(out.right_pressed && !out.left_pressed);
    CHECK(out.move_x > 0.99f);
    CHECK(!out.action && !out.action_pressed); /* the right button is not the action button here */
}

static void test_lr_overlapping_thumbs_lose_no_tap(void) {
    setup_lr();
    const TouchCircle lb = st.layout.stick, rb = st.layout.action;
    TouchPoint two[2] = {at(1, lb.x, lb.y), at(2, rb.x, rb.y)};
    frame(two, 1); /* the left thumb is down */
    CHECK(out.left_pressed);
    frame(two, 2); /* the right thumb lands while the left one is still down */
    CHECK(out.right_pressed && !out.left_pressed);
    CHECK_NEAR(out.move_x, 0.0f, 0.001); /* both held: they cancel as a direction ... */
    frame(&two[1], 1);                   /* left lifted, right still held */
    CHECK(!out.right_pressed && !out.left_pressed);
    CHECK(out.move_x > 0.99f);
}

static void test_lr_a_tap_elsewhere_is_the_pointer(void) {
    setup_lr();
    TouchPoint p = at(3, 640.0f, 300.0f); /* in the middle: a lane */
    frame(&p, 1);
    CHECK(out.fire && out.fire_pressed);
    CHECK_NEAR(out.aim_x, 640.0f, 0.01);
    CHECK(out.move_x == 0.0f && !out.left_pressed && !out.right_pressed);
    p = at(3, 400.0f, 300.0f); /* slides */
    frame(&p, 1);
    CHECK(out.fire && !out.fire_pressed);
    CHECK_NEAR(out.aim_x, 400.0f, 0.01);
}

static void test_lr_a_finger_sliding_onto_a_button_does_not_press_it(void) {
    setup_lr();
    const TouchCircle lb = st.layout.stick;
    TouchPoint p = at(4, 640.0f, 300.0f);
    frame(&p, 1);
    p = at(4, lb.x, lb.y);
    frame(&p, 1);
    CHECK(!out.left_pressed && out.move_x == 0.0f);
}

static void test_changing_scheme_forgets_the_fingers(void) {
    setup();
    const TouchCircle s = st.layout.stick;
    TouchPoint p = at(1, s.x + s.r, s.y);
    frame(&p, 1);
    CHECK(out.move_x > 0.9f);
    touch_set_scheme(&st, TOUCH_SCHEME_LEFT_RIGHT);
    CHECK(st.hold_n == 0 && !st.stick_on && st.knob_x == 0.0f);
    CHECK(st.scheme == TOUCH_SCHEME_LEFT_RIGHT);
}

/* ---- the pointer scheme (menus: only "back" is a control) -------------------------------------------- */

static void setup_pointer(void) {
    setup();
    touch_set_scheme(&st, TOUCH_SCHEME_POINTER);
    touch_layout_fit(&st.layout, TOUCH_SCHEME_POINTER, 0.0f, 0.0f, 1280.0f, 720.0f);
}

static void test_pointer_layout_keeps_back_in_the_corner(void) {
    setup_pointer();
    const TouchCircle b = st.layout.back;
    CHECK(b.x - b.r >= 0.0f && b.y - b.r >= 0.0f);
    CHECK(b.x + b.r <= 1280.0f && b.y + b.r <= 720.0f);
    CHECK(b.x < 200.0f && b.y > 560.0f); /* bottom left */
    TouchLayout wide;                    /* a window wider than 16:9 */
    touch_layout_fit(&wide, TOUCH_SCHEME_POINTER, -160.0f, 0.0f, 1440.0f, 720.0f);
    CHECK(wide.back.x - wide.back.r >= -160.0f);
}

static void test_pointer_scheme_everything_but_back_is_a_tap(void) {
    setup_pointer();
    /* where the stick, the action button and the keys button are in the stick scheme: now just the menu */
    TouchLayout stick_scheme;
    touch_layout_fit(&stick_scheme, TOUCH_SCHEME_STICK, 0.0f, 0.0f, 1280.0f, 720.0f);
    const TouchCircle spots[3] = {stick_scheme.stick, stick_scheme.action, stick_scheme.keys};
    for (int i = 0; i < 3; i++) {
        TouchPoint p = at(i + 1, spots[i].x + 0.5f * spots[i].r, spots[i].y);
        frame(&p, 1);
        CHECK(out.fire && out.fire_pressed);
        CHECK_NEAR(out.aim_x, spots[i].x + 0.5f * spots[i].r, 0.01);
        CHECK(out.move_x == 0.0f && !out.action && !out.action_pressed && !out.keys_pressed);
        CHECK(!st.stick_on && !st.action_on);
        frame(NULL, 0);
    }
}

static void test_pointer_scheme_back_still_acts_once(void) {
    setup_pointer();
    const TouchCircle b = st.layout.back;
    TouchPoint p = at(1, b.x, b.y);
    frame(&p, 1);
    CHECK(out.back_pressed && !out.fire && !out.fire_pressed);
    frame(&p, 1);
    CHECK(!out.back_pressed && !out.fire);
    frame(NULL, 0);
    /* a finger that slides onto back does not press it */
    TouchPoint q = at(2, 640.0f, 300.0f);
    frame(&q, 1);
    q = at(2, b.x, b.y);
    frame(&q, 1);
    CHECK(!out.back_pressed);
}

int main(void) {
    RUN(test_layout_inside_window_and_apart);
    RUN(test_no_fingers_means_no_input);
    RUN(test_stick_pushes_and_dead_zone);
    RUN(test_stick_keeps_the_finger_that_slid_out);
    RUN(test_direction_presses_are_one_shot);
    RUN(test_action_button_press_hold_release);
    RUN(test_back_and_keys_act_once_and_are_not_pointers);
    RUN(test_finger_sliding_onto_a_button_does_not_press_it);
    RUN(test_pointer_aim_fire_and_memory);
    RUN(test_two_thumbs_stick_and_pointer);
    RUN(test_a_second_pointer_finger_is_ignored);
    RUN(test_ids_may_be_reused_after_a_lift);
    RUN(test_release_all_and_too_many_fingers);
    RUN(test_lr_layout_is_symmetric_and_big);
    RUN(test_lr_buttons_step_once_per_tap);
    RUN(test_lr_overlapping_thumbs_lose_no_tap);
    RUN(test_lr_a_tap_elsewhere_is_the_pointer);
    RUN(test_lr_a_finger_sliding_onto_a_button_does_not_press_it);
    RUN(test_changing_scheme_forgets_the_fingers);
    RUN(test_pointer_layout_keeps_back_in_the_corner);
    RUN(test_pointer_scheme_everything_but_back_is_a_tap);
    RUN(test_pointer_scheme_back_still_acts_once);
    return TEST_SUMMARY();
}
