/* The tilt of a phone, from its accelerometer (see arcade/accel.h). */
#include <math.h>
#include <string.h>

#include "arcade/accel.h"

static float dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross3(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

/* The unit vector along v, or false when it is too short to have a direction. */
static bool unit3(float v[3]) {
    float len = sqrtf(dot3(v, v));
    if (!(len > 1e-6f))
        return false;
    v[0] /= len;
    v[1] /= len;
    v[2] /= len;
    return true;
}

void accel_init(Accel *a) {
    memset(a, 0, sizeof *a);
    a->g[2] = a->n[2] = -1.0f; /* flat on a table until told otherwise */
    a->ex[0] = 1.0f;
    a->ey[1] = 1.0f;
    a->settling = true;
    a->settle_left = ACCEL_SETTLE_S;
    a->rotation = -1;
}

void accel_recentre(Accel *a) {
    a->settling = true;
    a->settle_left = ACCEL_SETTLE_S;
}

/* The screen's right and up axes as seen from the level pose n: the plane perpendicular to n is the level
 * pose's horizontal plane; the right axis is the screen's x axis taken into it, the up axis is perpendicular
 * to both, on the side the screen's own up axis leans to (right x n: for a phone flat on a table that is y;
 * held upright it is the screen's normal, and a tilt of the top edge toward the player is "up"). A screen
 * that looks down is seen from the other side, so its up axis is turned round: the edge that dips is the
 * positive one whichever way the phone is held. */
static void lock_pose(Accel *a) {
    const float x[3] = {1.0f, 0.0f, 0.0f};
    float k = dot3(x, a->n);
    float ex[3] = {x[0] - k * a->n[0], x[1] - k * a->n[1], x[2] - k * a->n[2]};
    if (dot3(ex, ex) < ACCEL_MIN_PROJECTION * ACCEL_MIN_PROJECTION || !unit3(ex)) {
        /* the phone stands on its side (gravity along the screen's x axis): no pose to speak of, take it flat
         */
        a->n[0] = a->n[1] = 0.0f;
        a->n[2] = -1.0f;
        ex[0] = 1.0f;
        ex[1] = ex[2] = 0.0f;
    }
    float ey[3];
    cross3(ex, a->n, ey);
    /* A screen that looks down (held above the face) is seen from the other side: the top edge that dips is
     * still "up" to the player, so the up axis turns round. */
    if (a->n[2] > ACCEL_FACE_DOWN) {
        ey[0] = -ey[0];
        ey[1] = -ey[1];
        ey[2] = -ey[2];
    }
    memcpy(a->ex, ex, sizeof ex);
    memcpy(a->ey, ey, sizeof ey);
    unit3(a->ey);
}

void accel_to_screen(float ax, float ay, float az, int rotation, float out[3]) {
    /* The reading's components along the screen's right and up axes. Android's Display.getRotation() is the
     * way the picture is turned: 90 is the device turned a quarter counter-clockwise, which puts the
     * device's top edge on the left, so the screen's right is the device's -y and its up is +x. */
    float sx, sy;
    switch (rotation & 3) {
    case 1:
        sx = -ay;
        sy = ax;
        break;
    case 2:
        sx = -ax;
        sy = -ay;
        break;
    case 3:
        sx = ay;
        sy = -ax;
        break;
    default:
        sx = ax;
        sy = ay;
        break;
    }
    /* The reading points up; gravity points down. */
    out[0] = -sx;
    out[1] = -sy;
    out[2] = -az;
    unit3(out);
}

bool accel_feed(Accel *a, float ax, float ay, float az, int rotation, double t) {
    if (!isfinite(ax) || !isfinite(ay) || !isfinite(az) || !isfinite(t) || rotation < 0 || rotation > 3)
        return false;
    float mag = sqrtf(ax * ax + ay * ay + az * az) / ACCEL_G;
    if (mag < ACCEL_MIN_G || mag > ACCEL_MAX_G)
        return false;
    if (a->rotation >= 0 && rotation != a->rotation) /* turned round: the old level means nothing now */
        accel_recentre(a);
    a->rotation = rotation;

    float v[3];
    accel_to_screen(ax, ay, az, rotation, v);
    double dt = a->have ? t - a->last_t : 0.0;
    if (!(dt >= 0.0)) /* the clock went backwards: take it as a fresh start */
        dt = 0.0;
    if (!a->have) {
        memcpy(a->g, v, sizeof v);
    } else { /* (after a long silence k is 1: the reading is the truth) */
        float k = 1.0f - expf(-(float)dt / ACCEL_SMOOTH_S);
        for (int i = 0; i < 3; i++)
            a->g[i] += (v[i] - a->g[i]) * k;
        unit3(a->g);
    }
    a->have = true;
    a->last_t = t;

    if (a->settling) {
        memcpy(a->n, a->g, sizeof a->g); /* the level pose follows the hand */
        /* A silence (the app was in the background) is not time the hand had to settle in. */
        a->settle_left -= (float)(dt < ACCEL_MAX_STEP_S ? dt : ACCEL_MAX_STEP_S);
        if (a->settle_left <= 0.0f) {
            a->settling = false;
            lock_pose(a);
        }
    }
    return true;
}

bool accel_tilt(const Accel *a, float *x, float *y) {
    if (!a->have)
        return false;
    if (a->settling) {
        *x = *y = 0.0f;
        return true;
    }
    *x = arc_clampf(dot3(a->g, a->ex), -1.0f, 1.0f);
    *y = arc_clampf(dot3(a->g, a->ey), -1.0f, 1.0f);
    return true;
}
