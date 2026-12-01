/* The tilt of the device for games (arcade_tilt_*, gfx.h). The sensor's side lives in gfx_android.c and the
 * maths in core/src/accel.c; this file is the glue between them and the games, and the simulated phone that
 * stands in for the sensor on a computer. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "arcade/accel.h"
#include "arcade/gfx.h"
#include "gfx_accel.h"
#ifdef ARCADE_ANDROID
#include "gfx_android.h"
#endif

static struct {
    Accel acc;
    bool use;     /* a game asked for the tilt and there is something to deliver it */
    bool sim;     /* ARCADE_ACCEL_SIM=1: a made-up phone instead of a sensor (computers only) */
    double sim_t; /* the made-up phone's clock, seconds */
} A;

/* ---- the simulated phone ---------------------------------------------------------------------------
 * Held in landscape (rotation 1), leaning back 45 degrees like a phone being played, and rocked: the right
 * and left edges dip in turn every 7 s, the top and bottom every 4.6 s, by up to 35 and 20 degrees from
 * how it was held when the half second of settling ended (the rocking starts from there, so it swings both
 * ways round the level pose). The reading is what a real accelerometer would say, in the device's own axes,
 * so the whole path from the raw reading to the game is the one a phone takes. */
#define SIM_ROTATION 1
#define SIM_LEAN 0.7853982f /* 45 degrees */
#define SIM_ROLL 0.61f      /* about 35 degrees */
#define SIM_PITCH 0.35f     /* about 20 degrees */
#define SIM_ROLL_S 7.0f
#define SIM_PITCH_S 4.6f

static void sim_step(void) {
    A.sim_t += (double)ARC_DT;
    float since = (float)A.sim_t - ACCEL_SETTLE_S;
    float roll = SIM_ROLL * sinf(ARC_TAU * since / SIM_ROLL_S);
    float pitch = SIM_PITCH * sinf(ARC_TAU * since / SIM_PITCH_S);
    /* "up" (the direction an accelerometer reading points) in screen axes: x right, y up, z out */
    float ux = -sinf(roll);
    float uy = sinf(SIM_LEAN + pitch) * cosf(roll);
    float uz = cosf(SIM_LEAN + pitch) * cosf(roll);
    /* landscape: the screen's right is the device's -y, and its up is the device's +x */
    accel_feed(&A.acc, ACCEL_G * uy, -ACCEL_G * ux, ACCEL_G * uz, SIM_ROTATION, A.sim_t);
}

/* ---- the API ----------------------------------------------------------------------------------------- */

void gfx_accel_init(void) {
    memset(&A, 0, sizeof A);
#ifndef ARCADE_ANDROID
    const char *env = getenv("ARCADE_ACCEL_SIM");
    A.sim = env != NULL && env[0] == '1';
#endif
    accel_init(&A.acc);
}

bool arcade_tilt_use(bool on) {
    bool present = A.sim;
#ifdef ARCADE_ANDROID
    present = gfx_android_accel_present();
#endif
    bool want = on && present;
    if (want == A.use)
        return want;
    A.use = want;
    if (want) {
        accel_init(&A.acc); /* the pose held now is level, and nothing has been read yet */
        A.sim_t = 0.0;
    }
#ifdef ARCADE_ANDROID
    gfx_android_accel_enable(want);
#endif
    return want;
}

bool arcade_tilt(float *x, float *y) {
    if (!A.use)
        return false;
    return accel_tilt(&A.acc, x, y);
}

void arcade_tilt_recentre(void) {
    if (A.use)
        accel_recentre(&A.acc);
}

void arcade_tilt_test_sim(bool on) {
#ifndef ARCADE_ANDROID
    A.sim = on;
#else
    (void)on;
#endif
}

void gfx_accel_reset(void) {
    (void)arcade_tilt_use(false);
}

void gfx_accel_frame_end(void) {
    if (!A.use)
        return;
    if (A.sim)
        sim_step();
#ifdef ARCADE_ANDROID
    gfx_android_accel_frame();
#endif
}

void gfx_accel_push(float ax, float ay, float az, int rotation, double t) {
    if (A.use)
        (void)accel_feed(&A.acc, ax, ay, az, rotation, t);
}

void gfx_accel_resume(void) {
    arcade_tilt_recentre();
}
