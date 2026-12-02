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

/* ---- soft keys (a game's few hotkeys as buttons) ------------------------------------------------------ */

static void setup_keys(TouchScheme scheme, const char *keys) {
    setup();
    touch_set_scheme(&st, scheme);
    touch_layout_fit(&st.layout, scheme, 0.0f, 0.0f, 1280.0f, 720.0f);
    touch_set_keys(&st, keys);
}

static void check_soft_layout(TouchScheme scheme) {
    TouchLayout l;
    touch_layout_fit(&l, scheme, -160.0f, 0.0f, 1440.0f, 720.0f); /* a wider window than 16:9 */
    for (int i = 0; i < TOUCH_MAX_KEYS; i++) {
        const TouchCircle k = l.key[i];
        CHECK(k.x - k.r >= -160.0f && k.x + k.r <= 1440.0f);
        CHECK(k.y - k.r >= 100.0f && k.y + k.r <= 720.0f); /* the top of the screen is the games' */
        CHECK_NEAR(k.x, l.keys.x, 0.01);                   /* one column on the right edge */
        if (i > 0) {
            CHECK(k.y < l.key[i - 1].y); /* the first one is the lowest */
            /* the touch areas (the circle grown by the grab factor, 1.3) of neighbours stay apart */
            CHECK(l.key[i - 1].y - k.y > 2.0f * k.r * 1.3f);
        }
        /* not on any other control (the stick and the action button only exist off the tap-only scheme) */
        const TouchCircle *others[3] = {&l.back, &l.stick, &l.action};
        for (int j = 0; j < 3; j++) {
            float dx = k.x - others[j]->x, dy = k.y - others[j]->y, r = k.r * 1.3f + others[j]->r;
            CHECK(dx * dx + dy * dy > r * r);
        }
    }
    float dx = l.key[0].x - l.keys.x, dy = l.key[0].y - l.keys.y;
    if (scheme == TOUCH_SCHEME_POINTER)
        CHECK(dx * dx + dy * dy <
              1.0f); /* a tap-only screen has no keyboard button: the first takes its place */
    else
        CHECK(l.key[0].y < l.keys.y - 2.0f * l.keys.r * 1.3f); /* above the keyboard button, clear of it */
}

static void test_soft_key_layout_in_every_scheme(void) {
    check_soft_layout(TOUCH_SCHEME_STICK);
    check_soft_layout(TOUCH_SCHEME_LEFT_RIGHT);
    check_soft_layout(TOUCH_SCHEME_POINTER);
}

static void test_soft_key_types_its_character_once(void) {
    setup_keys(TOUCH_SCHEME_STICK, "RUC");
    const TouchCircle r = st.layout.key[0];
    TouchPoint p = at(1, r.x, r.y);
    frame(&p, 1);
    CHECK(out.typed == 'R');
    CHECK(st.soft_on[0] && !st.soft_on[1]); /* drawn lit while it is held */
    CHECK(!out.fire && !out.fire_pressed && !out.keys_pressed && !out.back_pressed && !out.action);
    frame(&p, 1);
    CHECK(out.typed == 0); /* held: it does not type again */
    CHECK(st.soft_on[0]);
    frame(NULL, 0);
    CHECK(out.typed == 0 && !st.soft_on[0]);
    frame(&p, 1);
    CHECK(out.typed == 'R'); /* the next tap types again */
}

static void test_each_soft_key_types_its_own_character(void) {
    setup_keys(TOUCH_SCHEME_STICK, "RUC");
    const char want[3] = {'R', 'U', 'C'};
    for (int i = 0; i < 3; i++) {
        TouchPoint p = at(i + 1, st.layout.key[i].x, st.layout.key[i].y);
        frame(&p, 1);
        CHECK(out.typed == want[i]);
        frame(NULL, 0);
    }
    /* the slot after the last one is not a button: it is the pointer */
    TouchPoint q = at(9, st.layout.key[3].x, st.layout.key[3].y);
    frame(&q, 1);
    CHECK(out.typed == 0 && out.fire_pressed);
}

static void test_soft_keys_work_in_every_scheme(void) {
    const TouchScheme all[3] = {TOUCH_SCHEME_STICK, TOUCH_SCHEME_LEFT_RIGHT, TOUCH_SCHEME_POINTER};
    for (int i = 0; i < 3; i++) {
        setup_keys(all[i], "P");
        TouchPoint p = at(1, st.layout.key[0].x, st.layout.key[0].y);
        frame(&p, 1);
        CHECK(out.typed == 'P');
        CHECK(!out.fire && !out.fire_pressed); /* a button, not a tap on the field */
        frame(NULL, 0);
    }
}

static void test_without_soft_keys_the_column_is_the_field(void) {
    setup_keys(TOUCH_SCHEME_STICK, "");
    TouchPoint p = at(1, st.layout.key[0].x, st.layout.key[0].y);
    frame(&p, 1);
    CHECK(out.typed == 0 && out.fire_pressed);
}

static void test_a_finger_sliding_onto_a_soft_key_does_not_press_it(void) {
    setup_keys(TOUCH_SCHEME_POINTER, "R");
    TouchPoint p = at(1, 400.0f, 300.0f);
    frame(&p, 1);
    p = at(1, st.layout.key[0].x, st.layout.key[0].y);
    frame(&p, 1);
    CHECK(out.typed == 0 && !st.soft_on[0]);
    /* and a finger that presses it and slides off is not a pointer either */
    frame(NULL, 0);
    p = at(2, st.layout.key[0].x, st.layout.key[0].y);
    frame(&p, 1);
    CHECK(out.typed == 'R');
    p = at(2, 400.0f, 300.0f);
    frame(&p, 1);
    CHECK(!out.fire && !out.fire_pressed);
}

static void test_a_soft_key_does_not_disturb_the_stick(void) {
    setup_keys(TOUCH_SCHEME_STICK, "RUC");
    const TouchCircle s = st.layout.stick;
    TouchPoint two[2] = {at(1, s.x + s.r, s.y), at(2, st.layout.key[0].x, st.layout.key[0].y)};
    frame(two, 2);
    CHECK(out.typed == 'R' && out.move_x > 0.9f); /* one thumb steers, the other taps R */
    frame(&two[0], 1);                            /* R lifted, the stick is still held */
    CHECK(out.typed == 0 && out.move_x > 0.9f);
}

static void test_two_soft_keys_at_once(void) {
    setup_keys(TOUCH_SCHEME_STICK, "RUC");
    TouchPoint two[2] = {at(1, st.layout.key[0].x, st.layout.key[0].y),
                         at(2, st.layout.key[2].x, st.layout.key[2].y)};
    frame(two, 2);
    CHECK(out.typed == 'R' || out.typed == 'C'); /* one character per frame is what ArcadeInput carries */
    CHECK(st.soft_on[0] && st.soft_on[2] && !st.soft_on[1]);
}

static void test_set_keys_cleans_the_list(void) {
    setup();
    touch_set_keys(&st, "A B\tC\x01"
                        "DEFG");
    CHECK(st.soft_n == TOUCH_MAX_KEYS); /* spaces and control characters are skipped, the rest is cut */
    CHECK(st.soft[0] == 'A' && st.soft[1] == 'B' && st.soft[2] == 'C' && st.soft[3] == 'D');
    CHECK(st.soft[4] == '\0');
    touch_set_keys(&st, "+-");
    CHECK(st.soft_n == 2 && st.soft[0] == '+' && st.soft[1] == '-'); /* any printable character */
    touch_set_keys(&st, NULL);
    CHECK(st.soft_n == 0 && st.soft[0] == '\0');
    touch_set_keys(&st, "\xC3\xA9"); /* not ASCII: ArcadeInput.typed cannot carry it */
    CHECK(st.soft_n == 0);
}

static void test_changing_the_soft_keys_leaves_the_finger_on_nothing(void) {
    setup_keys(TOUCH_SCHEME_STICK, "RUC");
    TouchPoint p = at(1, st.layout.key[1].x, st.layout.key[1].y);
    frame(&p, 1);
    CHECK(out.typed == 'U' && st.soft_on[1]);
    touch_set_keys(&st, "P"); /* the next game, with the thumb still down */
    frame(&p, 1);
    CHECK(out.typed == 0 && !out.fire && !out.fire_pressed && !st.soft_on[0] && !st.soft_on[1]);
    frame(NULL, 0);
    p = at(1, st.layout.key[0].x, st.layout.key[0].y);
    frame(&p, 1);
    CHECK(out.typed == 'P'); /* after the lift it counts again */

    /* a set of the same size: the old finger must not light the new key that happens to be under it */
    touch_set_keys(&st, "RUC");
    p = at(2, st.layout.key[1].x, st.layout.key[1].y);
    frame(&p, 1);
    touch_set_keys(&st, "PQS");
    frame(&p, 1);
    CHECK(out.typed == 0 && !st.soft_on[1]);
}

static void test_a_scheme_change_forgets_a_held_soft_key(void) {
    setup_keys(TOUCH_SCHEME_STICK, "R");
    TouchPoint p = at(1, st.layout.key[0].x, st.layout.key[0].y);
    frame(&p, 1);
    CHECK(st.soft_on[0]);
    touch_set_scheme(&st, TOUCH_SCHEME_POINTER);
    CHECK(!st.soft_on[0]); /* the soft keys themselves stay: the game asked for them, not for a scheme */
    CHECK(st.soft_n == 1);
}

/* ---- the fingers' scheme: two pointers, no pad ------------------------------------------------------ */

static void setup_fingers(const char *keys) {
    setup_keys(TOUCH_SCHEME_FINGERS, keys);
}

static void test_fingers_layout_has_only_back_keys_and_soft_keys(void) {
    TouchLayout l;
    touch_layout_fit(&l, TOUCH_SCHEME_FINGERS, -160.0f, 0.0f, 1440.0f, 720.0f); /* wider than 16:9 */
    CHECK(l.back.x < 0.0f + 100.0f && l.back.y + l.back.r <= 720.0f);           /* bottom left corner */
    CHECK(l.keys.x > 1280.0f - 100.0f && l.keys.y + l.keys.r <= 720.0f);
    CHECK_NEAR(l.back.y, l.keys.y, 0.01); /* the two corners are level */
    CHECK_NEAR(l.back.x - l.back.r, -160.0f + 48.0f, 0.01);
    CHECK_NEAR(l.keys.x + l.keys.r, 1440.0f - 48.0f, 0.01);
    CHECK(l.stick.r == 0.0f && l.action.r == 0.0f); /* no pad */
    check_soft_layout(TOUCH_SCHEME_FINGERS); /* the soft keys stand above the keyboard button, clear of it */
}

static void test_fingers_first_and_second_pointer(void) {
    setup_fingers("");
    TouchPoint a = at(1, 400.0f, 300.0f), b = at(2, 800.0f, 350.0f);
    frame(&a, 1);
    CHECK(out.touches == 1 && out.fire && out.fire_pressed);
    CHECK_NEAR(out.aim_x, 400.0f, 0.01);
    TouchPoint two[2] = {a, b};
    frame(two, 2);
    CHECK(out.touches == 2 && out.fire);
    CHECK(!out.fire_pressed);            /* the second finger is not another click */
    CHECK_NEAR(out.aim_x, 400.0f, 0.01); /* the first finger stays the pointer */
    CHECK_NEAR(out.aim2_x, 800.0f, 0.01);
    CHECK_NEAR(out.aim2_y, 350.0f, 0.01);
}

static void test_fingers_a_third_finger_is_ignored(void) {
    setup_fingers("");
    TouchPoint three[3] = {at(1, 300.0f, 300.0f), at(2, 600.0f, 300.0f), at(3, 900.0f, 300.0f)};
    frame(three, 3);
    CHECK(out.touches == 2);
    CHECK_NEAR(out.aim2_x, 600.0f, 0.01);
    three[1].x = 650.0f; /* nothing the third finger does counts */
    three[2].x = 100.0f;
    frame(three, 3);
    CHECK(out.touches == 2 && out.aim2_x == 650.0f && out.aim_x == 300.0f);
}

static void test_fingers_when_the_first_lifts_the_second_takes_over(void) {
    setup_fingers("");
    TouchPoint two[2] = {at(1, 300.0f, 300.0f), at(2, 900.0f, 400.0f)};
    frame(two, 2);
    frame(&two[1], 1); /* finger 1 is lifted */
    CHECK(out.touches == 1 && out.fire);
    CHECK_NEAR(out.aim_x, 900.0f, 0.01); /* the pointer is the finger that is left */
    CHECK_NEAR(out.aim_y, 400.0f, 0.01);
    CHECK(!out.fire_pressed); /* it was down already */
    frame(NULL, 0);
    CHECK(out.touches == 0 && !out.fire);
    CHECK_NEAR(out.aim_x, 900.0f, 0.01); /* the pointer stays where the finger was */
}

static void test_fingers_back_and_keys_are_not_pointers(void) {
    setup_fingers("G");
    const TouchCircle b = st.layout.back, k = st.layout.keys, g = st.layout.key[0];
    TouchPoint p = at(1, b.x, b.y);
    frame(&p, 1);
    CHECK(out.back_pressed && out.touches == 0 && !out.fire);
    frame(NULL, 0);
    p = at(2, k.x, k.y);
    frame(&p, 1);
    CHECK(out.keys_pressed && out.touches == 0);
    frame(NULL, 0);
    p = at(3, g.x, g.y);
    frame(&p, 1);
    CHECK(out.typed == 'G' && out.touches == 0 && !out.fire);
    /* with a button held, the fingers on the glass are still the pointers */
    TouchPoint two[3] = {p, at(4, 500.0f, 300.0f), at(5, 700.0f, 320.0f)};
    frame(two, 3);
    CHECK(out.touches == 2 && out.aim_x == 500.0f && out.aim2_x == 700.0f);
}

static void test_fingers_there_is_no_pad_under_a_finger_scheme(void) {
    setup_fingers("");
    /* where the stick and the action button are in the other schemes */
    TouchLayout pad;
    touch_layout_fit(&pad, TOUCH_SCHEME_STICK, 0.0f, 0.0f, 1280.0f, 720.0f);
    TouchPoint p = at(1, pad.stick.x, pad.stick.y);
    frame(&p, 1);
    CHECK(out.touches == 1 && out.fire && out.move_x == 0.0f && out.move_y == 0.0f);
    p = at(2, pad.action.x, pad.action.y);
    TouchPoint two[2] = {at(1, pad.stick.x, pad.stick.y), p};
    frame(two, 2);
    CHECK(out.touches == 2 && !out.action && !out.action_pressed);
}

static void test_other_schemes_still_have_one_pointer(void) {
    TouchScheme all[3] = {TOUCH_SCHEME_STICK, TOUCH_SCHEME_LEFT_RIGHT, TOUCH_SCHEME_POINTER};
    for (int i = 0; i < 3; i++) {
        setup_keys(all[i], "");
        TouchPoint two[2] = {at(1, 640.0f, 200.0f), at(2, 700.0f, 220.0f)};
        frame(two, 2);
        CHECK(out.touches == 1 && out.fire && out.aim_x == 640.0f);
    }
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
    RUN(test_soft_key_layout_in_every_scheme);
    RUN(test_soft_key_types_its_character_once);
    RUN(test_each_soft_key_types_its_own_character);
    RUN(test_soft_keys_work_in_every_scheme);
    RUN(test_without_soft_keys_the_column_is_the_field);
    RUN(test_a_finger_sliding_onto_a_soft_key_does_not_press_it);
    RUN(test_a_soft_key_does_not_disturb_the_stick);
    RUN(test_two_soft_keys_at_once);
    RUN(test_set_keys_cleans_the_list);
    RUN(test_changing_the_soft_keys_leaves_the_finger_on_nothing);
    RUN(test_a_scheme_change_forgets_a_held_soft_key);
    RUN(test_fingers_layout_has_only_back_keys_and_soft_keys);
    RUN(test_fingers_first_and_second_pointer);
    RUN(test_fingers_a_third_finger_is_ignored);
    RUN(test_fingers_when_the_first_lifts_the_second_takes_over);
    RUN(test_fingers_back_and_keys_are_not_pointers);
    RUN(test_fingers_there_is_no_pad_under_a_finger_scheme);
    RUN(test_other_schemes_still_have_one_pointer);
    return TEST_SUMMARY();
}
