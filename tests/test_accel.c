/* The tilt of a phone from its accelerometer (core/src/accel.c). */
#include <math.h>

#include "arcade/accel.h"
#include "arcade_test.h"

#define HZ 50.0
#define DT (1.0 / HZ)

typedef struct Clock {
    double t;
} Clock;

/* The reading (m/s^2, device axes) of a phone whose gravity direction in SCREEN axes is g (unit), at screen
 * rotation `rot`: the inverse of what the module does, written out the other way round. The reading points
 * up, gravity down. */
static void reading(const double g[3], int rot, float out[3]) {
    double sx = -g[0] * ACCEL_G, sy = -g[1] * ACCEL_G;
    double ax, ay;
    switch (rot) {
    case 1:
        ax = sy;
        ay = -sx;
        break;
    case 2:
        ax = -sx;
        ay = -sy;
        break;
    case 3:
        ax = -sy;
        ay = sx;
        break;
    default:
        ax = sx;
        ay = sy;
        break;
    }
    out[0] = (float)ax;
    out[1] = (float)ay;
    out[2] = (float)(-g[2] * ACCEL_G);
}

/* Hold the pose g for `seconds`. */
static void hold(Accel *a, Clock *c, const double g[3], int rot, double seconds) {
    float r[3];
    reading(g, rot, r);
    for (double e = 0.0; e < seconds - 1e-9; e += DT) {
        c->t += DT;
        accel_feed(a, r[0], r[1], r[2], rot, c->t);
    }
}

static void unit(double v[3]) {
    double l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] /= l;
    v[1] /= l;
    v[2] /= l;
}

/* v turned by `angle` about the unit axis (Rodrigues). */
static void turn(const double v[3], const double k[3], double angle, double out[3]) {
    double c = cos(angle), s = sin(angle);
    double kv = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
    double kxv[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
    for (int i = 0; i < 3; i++)
        out[i] = v[i] * c + kxv[i] * s + k[i] * kv * (1.0 - c);
}

/* A phone held at `phi` degrees from flat (0 = lying face up, 90 = upright in front of you, 135 = leaning
 * back past upright, the screen looking down): its gravity direction in screen axes. */
static void held_at(double phi_deg, double g[3]) {
    double phi = phi_deg * ARC_PI / 180.0;
    g[0] = 0.0;
    g[1] = -sin(phi);
    g[2] = -cos(phi);
}

/* The pose g turned about a horizontal axis so that the screen's `edge` ('r' right, 't' top) dips by `deg`:
 * the way it is turned is whichever makes gravity gain that edge's axis (a lower edge has gravity along it).
 */
static void dip(const double g[3], char edge, double deg, double out[3]) {
    double axis[3];
    if (edge ==
        't') { /* top edge: a turn about the screen's x axis (it is horizontal when held like held_at) */
        axis[0] = 1.0;
        axis[1] = axis[2] = 0.0;
    } else { /* right edge: about the horizontal axis in the screen's y-z plane, perpendicular to g */
        axis[0] = 0.0;
        axis[1] = -g[2];
        axis[2] = g[1];
        unit(axis);
    }
    int along = edge == 't' ? 1 : 0;
    double a = deg * ARC_PI / 180.0, p[3], m[3];
    turn(g, axis, a, p);
    turn(g, axis, -a, m);
    /* The edge dips when gravity gains its axis. Held upright, the top edge dips either way (a turn about x
     * lowers it whichever way it leans): the face-up meaning decides, the screen toward the sky. */
    double gain_p = p[along] - g[along], gain_m = m[along] - g[along];
    const double *pick = fabs(gain_p - gain_m) < 1e-6 ? (p[2] < m[2] ? p : m) : (gain_p > gain_m ? p : m);
    for (int i = 0; i < 3; i++)
        out[i] = pick[i];
}

static void test_the_reading_is_turned_into_the_screens_axes(void) {
    float g[3];
    for (int rot = 0; rot < 4; rot++) { /* flat on a table: gravity into the screen, whatever the rotation */
        accel_to_screen(0.0f, 0.0f, ACCEL_G, rot, g);
        CHECK_NEAR(g[0], 0.0, 1e-6);
        CHECK_NEAR(g[1], 0.0, 1e-6);
        CHECK_NEAR(g[2], -1.0, 1e-6);
    }
    /* A phone in its natural orientation (rotation 0) whose right edge dips by 30 degrees: gravity gains +x
     * and the reading, which points up, loses x. */
    accel_to_screen(-0.5f * ACCEL_G, 0.0f, 0.866025f * ACCEL_G, 0, g);
    CHECK_NEAR(g[0], 0.5, 1e-4);
    CHECK_NEAR(g[1], 0.0, 1e-6);
    /* Rotation 90: the picture is turned a quarter clockwise, the device a quarter counter-clockwise, so the
     * device's top edge is on the player's left and the screen's right is the device's bottom edge: when the
     * screen's right edge dips, the device's bottom edge is low and the reading (up) gains +y. */
    accel_to_screen(0.0f, 0.5f * ACCEL_G, 0.866025f * ACCEL_G, 1, g);
    CHECK_NEAR(g[0], 0.5, 1e-4);
    /* ... and the screen's top edge is the device's right edge: when it dips the reading loses x. */
    accel_to_screen(-0.5f * ACCEL_G, 0.0f, 0.866025f * ACCEL_G, 1, g);
    CHECK_NEAR(g[1], 0.5, 1e-4);
    /* Rotation 270 is the other way round: the screen's right is the device's top edge. */
    accel_to_screen(0.0f, -0.5f * ACCEL_G, 0.866025f * ACCEL_G, 3, g);
    CHECK_NEAR(g[0], 0.5, 1e-4);
    accel_to_screen(0.5f * ACCEL_G, 0.0f, 0.866025f * ACCEL_G, 3, g);
    CHECK_NEAR(g[1], 0.5, 1e-4);
    /* Upside down (180): both axes flip. */
    accel_to_screen(0.5f * ACCEL_G, 0.0f, 0.866025f * ACCEL_G, 2, g);
    CHECK_NEAR(g[0], 0.5, 1e-4);
    accel_to_screen(0.0f, 0.5f * ACCEL_G, 0.866025f * ACCEL_G, 2, g);
    CHECK_NEAR(g[1], 0.5, 1e-4);
    /* The result is a direction, whatever the strength of the reading. */
    accel_to_screen(3.0f, 4.0f, 12.0f, 0, g);
    CHECK_NEAR(g[0] * g[0] + g[1] * g[1] + g[2] * g[2], 1.0, 1e-5);
}

static void test_the_inverse_in_the_tests_matches_the_module(void) {
    for (int rot = 0; rot < 4; rot++) {
        double g[3] = {0.3, -0.5, -0.8};
        unit(g);
        float r[3], out[3];
        reading(g, rot, r);
        accel_to_screen(r[0], r[1], r[2], rot, out);
        for (int i = 0; i < 3; i++)
            CHECK_NEAR(out[i], g[i], 1e-5);
    }
}

static void test_nothing_is_known_before_the_first_reading(void) {
    Accel a;
    accel_init(&a);
    float x = 7.0f, y = 7.0f;
    CHECK(!accel_tilt(&a, &x, &y));
    CHECK(x == 7.0f && y == 7.0f); /* untouched */
}

static void test_the_pose_at_the_start_is_level_after_the_hand_settles(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3];
    held_at(50.0, g);
    float x, y;
    hold(&a, &c, g, 1, 0.2);
    CHECK(accel_tilt(&a, &x, &y)); /* the sensor works... */
    CHECK(x == 0.0f && y == 0.0f); /* ... and the hand is still settling */
    CHECK(a.settling);
    double moved[3];
    dip(g, 'r', 10.0, moved);
    hold(&a, &c, moved, 1, 0.2); /* the hand wanders while settling: the level follows it */
    CHECK(a.settling);
    hold(&a, &c, moved, 1, 0.5);
    CHECK(!a.settling);
    CHECK(accel_tilt(&a, &x, &y));
    CHECK_NEAR(x, 0.0, 0.01); /* the pose it settled in is level, not the one it began in, not a table */
    CHECK_NEAR(y, 0.0, 0.01);
}

static void check_tilts_by_angle_from_a_pose(double phi_deg) {
    static const double angles[] = {5.0, 15.0, 30.0, 45.0};
    for (int rot = 0; rot < 4; rot++)
        for (int e = 0; e < 2; e++)
            for (size_t i = 0; i < sizeof angles / sizeof angles[0]; i++) {
                Accel a;
                accel_init(&a);
                Clock c = {0.0};
                double g[3], tilted[3];
                held_at(phi_deg, g);
                hold(&a, &c, g, rot, 1.0);
                dip(g, e == 0 ? 'r' : 't', angles[i], tilted);
                hold(&a, &c, tilted, rot, 1.0);
                float x, y;
                CHECK(accel_tilt(&a, &x, &y));
                double want = sin(angles[i] * ARC_PI / 180.0);
                CHECK_NEAR(e == 0 ? x : y, want, 0.01); /* the edge that dips... */
                CHECK_NEAR(e == 0 ? y : x, 0.0, 0.01);  /* ... and nothing on the other axis */
            }
}

static void test_a_dipping_edge_is_a_positive_tilt_whatever_the_pose(void) {
    check_tilts_by_angle_from_a_pose(0.0);   /* flat on a table */
    check_tilts_by_angle_from_a_pose(25.0);  /* in the lap */
    check_tilts_by_angle_from_a_pose(60.0);  /* held up */
    check_tilts_by_angle_from_a_pose(90.0);  /* upright */
    check_tilts_by_angle_from_a_pose(135.0); /* above the face, the screen looking down */
}

/* The y tilt after holding the pose at `phi` degrees and then turning it to `to` degrees (the same family:
 * gravity = (0, -sin, -cos)). */
static double y_tilt_between(double phi, double to) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3], t[3];
    held_at(phi, g);
    held_at(to, t);
    hold(&a, &c, g, 0, 1.0);
    hold(&a, &c, t, 0, 1.0);
    float x, y;
    accel_tilt(&a, &x, &y);
    return y;
}

static void test_upright_keeps_the_face_up_meaning_until_the_screen_clearly_looks_down(void) {
    /* A little past upright (n_z < ACCEL_FACE_DOWN): the top edge toward the player is still positive, which
     * is gravity gaining -z, which is the pose angle shrinking. */
    CHECK(y_tilt_between(95.0, 85.0) > 0.15);
    CHECK(y_tilt_between(95.0, 105.0) < -0.15);
    /* Clearly looking down (105 degrees: n_z = 0.26): the edge that dips is positive; its gravity gains +y,
     * which is the pose angle growing. */
    CHECK(y_tilt_between(105.0, 115.0) > 0.15);
    CHECK(y_tilt_between(105.0, 95.0) < -0.15);
    /* The same on the face-up side: the dipping top edge is the pose angle shrinking. */
    CHECK(y_tilt_between(60.0, 50.0) > 0.15);
    CHECK(y_tilt_between(60.0, 70.0) < -0.15);
}

static void test_the_other_way_is_negative(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3], t[3];
    held_at(40.0, g);
    hold(&a, &c, g, 1, 1.0);
    dip(g, 'r', 20.0, t);
    for (int i = 0; i < 3; i++) /* the left edge dips: the mirror image of the right one about the pose */
        t[i] = 2.0 * g[i] - t[i];
    unit(t);
    hold(&a, &c, t, 1, 1.0);
    float x, y;
    accel_tilt(&a, &x, &y);
    CHECK(x < -0.3 && x > -0.36);
}

static void test_the_tilt_is_clamped_to_one_g(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double flat[3] = {0.0, 0.0, -1.0}, side[3] = {1.0, 0.0, 0.0}, other[3] = {-1.0, 0.0, 0.0};
    hold(&a, &c, flat, 0, 1.0);
    hold(&a, &c, side, 0, 1.0); /* the right edge straight down */
    float x, y;
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 1.0, 1e-3);
    CHECK(x <= 1.0f);
    hold(&a, &c, other, 0, 1.0);
    accel_tilt(&a, &x, &y);
    CHECK(x >= -1.0f);
    CHECK_NEAR(x, -1.0, 1e-3);
}

static void test_a_phone_that_stands_on_its_side_is_taken_as_flat(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double side[3] = {1.0, 0.0, 0.0}, flat[3] = {0.0, 0.0, -1.0};
    hold(&a, &c, side, 0, 1.0); /* the level pose is the right edge down: no right axis to speak of */
    CHECK(!a.settling);
    CHECK_NEAR(a.n[2], -1.0, 1e-6);
    float x, y;
    hold(&a, &c, flat, 0, 1.0);
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 0.0, 0.01);
    CHECK_NEAR(y, 0.0, 0.01);
}

static void test_the_side_pose_threshold_is_where_the_right_axis_gets_too_short(void) {
    for (int k = 0; k < 2; k++) {
        /* gravity this far along the screen's x axis: sin of the angle from the screen's plane */
        double along = k == 0 ? 0.96 : 0.90; /* the right axis' length is sqrt(1 - along^2): 0.28, 0.44 */
        Accel a;
        accel_init(&a);
        Clock c = {0.0};
        double g[3] = {along, 0.0, -sqrt(1.0 - along * along)};
        hold(&a, &c, g, 0, 1.0);
        CHECK(!a.settling);
        if (k == 0) {
            CHECK_NEAR(a.n[2], -1.0, 1e-6); /* too short: taken as flat */
        } else {
            CHECK_NEAR(a.n[0], along, 1e-4); /* long enough: the pose is kept */
            CHECK_NEAR(a.ex[0] * a.ex[0] + a.ex[1] * a.ex[1] + a.ex[2] * a.ex[2], 1.0, 1e-5);
        }
    }
}

static void test_a_silence_is_not_time_for_the_hand_to_settle_in(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double flat[3] = {0.0, 0.0, -1.0}, g[3];
    hold(&a, &c, flat, 0, 1.0);
    accel_recentre(&a); /* the app comes back to the front */
    dip(flat, 'r', 20.0, g);
    float r[3], x, y;
    reading(g, 0, r);
    CHECK(accel_feed(&a, r[0], r[1], r[2], 0, c.t + 60.0)); /* the first reading, a minute after the last */
    CHECK(a.settling);                                      /* it counts for a moment, not for a minute */
    CHECK(accel_tilt(&a, &x, &y) && x == 0.0f && y == 0.0f);
    CHECK(a.settle_left > ACCEL_SETTLE_S - ACCEL_MAX_STEP_S - 1e-6 && a.settle_left < ACCEL_SETTLE_S);
}

static void test_gravity_is_smoothed_not_followed_instantly(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double flat[3] = {0.0, 0.0, -1.0}, g[3];
    hold(&a, &c, flat, 0, 1.0);
    dip(flat, 'r', 30.0, g);
    float r[3];
    reading(g, 0, r);
    float x, y;
    c.t += DT;
    accel_feed(&a, r[0], r[1], r[2], 0, c.t); /* one reading of a 30 degree tilt... */
    accel_tilt(&a, &x, &y);
    CHECK(x > 0.05 && x < 0.25);  /* ... moves the tilt only part of the way (0.5 is the destination) */
    for (int i = 0; i < 2; i++) { /* three readings = one time constant: about 63 percent */
        c.t += DT;
        accel_feed(&a, r[0], r[1], r[2], 0, c.t);
    }
    accel_tilt(&a, &x, &y);
    CHECK(x > 0.5 * 0.5 && x < 0.5 * 0.75);
    hold(&a, &c, g, 0, 1.0);
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 0.5, 0.005);
}

static void test_readings_that_are_not_gravity_are_ignored(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double flat[3] = {0.0, 0.0, -1.0};
    hold(&a, &c, flat, 0, 1.0);
    float before[3] = {a.g[0], a.g[1], a.g[2]};
    CHECK(!accel_feed(&a, NAN, 0.0f, ACCEL_G, 0, c.t + 0.02));
    CHECK(!accel_feed(&a, 0.0f, INFINITY, ACCEL_G, 0, c.t + 0.02));
    CHECK(!accel_feed(&a, 0.0f, 0.0f, ACCEL_G, 0, NAN));
    CHECK(!accel_feed(&a, 0.0f, 0.0f, 0.0f, 0, c.t + 0.02));              /* free fall */
    CHECK(!accel_feed(&a, 0.0f, 0.0f, 0.2f * ACCEL_G, 0, c.t + 0.02));    /* nearly */
    CHECK(!accel_feed(&a, 5.0f * ACCEL_G, 0.0f, ACCEL_G, 0, c.t + 0.02)); /* a knock */
    CHECK(!accel_feed(&a, 0.0f, 0.0f, ACCEL_G, -1, c.t + 0.02));          /* no such rotation */
    CHECK(!accel_feed(&a, 0.0f, 0.0f, ACCEL_G, 4, c.t + 0.02));
    for (int i = 0; i < 3; i++)
        CHECK(a.g[i] == before[i]);
    CHECK(accel_feed(&a, 0.0f, 0.0f, ACCEL_G * 0.4f, 0, c.t + 0.02)); /* weak but gravity-ish: taken */
    CHECK(accel_feed(&a, 0.0f, 0.0f, ACCEL_G * 2.9f, 0, c.t + 0.04));
}

static void test_turning_the_phone_round_asks_for_a_new_level(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3], t[3];
    held_at(45.0, g);
    hold(&a, &c, g, 1, 1.0);
    dip(g, 'r', 20.0, t);
    hold(&a, &c, t, 1, 1.0);
    float x, y;
    accel_tilt(&a, &x, &y);
    CHECK(x > 0.3);
    CHECK(!a.settling);
    hold(&a, &c, t, 3, 0.1); /* the player turned the phone round: the screen rotates by 180 degrees */
    CHECK(a.settling);
    accel_tilt(&a, &x, &y);
    CHECK(x == 0.0f && y == 0.0f);
    hold(&a, &c, t, 3, 1.0);
    CHECK(!a.settling);
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 0.0, 0.02); /* wherever it is now is level */
}

static void test_recentre_makes_the_pose_held_now_the_level(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3], t[3];
    held_at(30.0, g);
    hold(&a, &c, g, 1, 1.0);
    dip(g, 't', 25.0, t);
    hold(&a, &c, t, 1, 1.0);
    float x, y;
    accel_tilt(&a, &x, &y);
    CHECK(y > 0.35);
    accel_recentre(&a); /* the game resumes with the phone held like this */
    accel_tilt(&a, &x, &y);
    CHECK(x == 0.0f && y == 0.0f);
    hold(&a, &c, t, 1, 1.0);
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 0.0, 0.01);
    CHECK_NEAR(y, 0.0, 0.01);
    double more[3];
    dip(t, 't', 10.0, more);
    hold(&a, &c, more, 1, 1.0);
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(y, sin(10.0 * ARC_PI / 180.0), 0.01);
}

static void test_a_long_silence_or_a_clock_that_runs_backwards_is_survived(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double flat[3] = {0.0, 0.0, -1.0}, g[3];
    hold(&a, &c, flat, 0, 1.0);
    dip(flat, 'r', 30.0, g);
    float r[3], x, y;
    reading(g, 0, r);
    CHECK(accel_feed(&a, r[0], r[1], r[2], 0, c.t + 30.0)); /* the app was in the background */
    accel_tilt(&a, &x, &y);
    CHECK_NEAR(x, 0.5, 0.01); /* no history worth blending with: the reading is the truth */
    CHECK(accel_feed(&a, r[0], r[1], r[2], 0, 1.0)); /* the clock went back */
    accel_tilt(&a, &x, &y);
    CHECK(isfinite(x) && isfinite(y));
}

static void test_the_level_pose_is_a_proper_frame(void) {
    Accel a;
    accel_init(&a);
    Clock c = {0.0};
    double g[3];
    held_at(70.0, g);
    hold(&a, &c, g, 0, 1.0);
    float dot_rn = a.ex[0] * a.n[0] + a.ex[1] * a.n[1] + a.ex[2] * a.n[2];
    float dot_un = a.ey[0] * a.n[0] + a.ey[1] * a.n[1] + a.ey[2] * a.n[2];
    float dot_ru = a.ex[0] * a.ey[0] + a.ex[1] * a.ey[1] + a.ex[2] * a.ey[2];
    CHECK_NEAR(dot_rn, 0.0, 1e-5);
    CHECK_NEAR(dot_un, 0.0, 1e-5);
    CHECK_NEAR(dot_ru, 0.0, 1e-5);
    CHECK_NEAR(a.ex[0], 1.0, 1e-5); /* the right axis is the screen's x for a phone that is not on its side */
}

int main(void) {
    RUN(test_the_reading_is_turned_into_the_screens_axes);
    RUN(test_the_inverse_in_the_tests_matches_the_module);
    RUN(test_nothing_is_known_before_the_first_reading);
    RUN(test_the_pose_at_the_start_is_level_after_the_hand_settles);
    RUN(test_a_dipping_edge_is_a_positive_tilt_whatever_the_pose);
    RUN(test_upright_keeps_the_face_up_meaning_until_the_screen_clearly_looks_down);
    RUN(test_the_other_way_is_negative);
    RUN(test_the_tilt_is_clamped_to_one_g);
    RUN(test_a_phone_that_stands_on_its_side_is_taken_as_flat);
    RUN(test_the_side_pose_threshold_is_where_the_right_axis_gets_too_short);
    RUN(test_a_silence_is_not_time_for_the_hand_to_settle_in);
    RUN(test_gravity_is_smoothed_not_followed_instantly);
    RUN(test_readings_that_are_not_gravity_are_ignored);
    RUN(test_turning_the_phone_round_asks_for_a_new_level);
    RUN(test_recentre_makes_the_pose_held_now_the_level);
    RUN(test_a_long_silence_or_a_clock_that_runs_backwards_is_survived);
    RUN(test_the_level_pose_is_a_proper_frame);
    return TEST_SUMMARY();
}
