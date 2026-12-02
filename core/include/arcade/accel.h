/* The tilt of a phone, from its accelerometer. Pure C99: no raylib, no Android in this file.
 *
 * A game steered by tilting the device (Post It) wants one thing: "which edge of the screen is the low one,
 * and by how much, compared to how I was holding it a moment ago". This module turns the raw accelerometer
 * into that.
 *
 *  - The raw reading is in the device's own axes (x right, y up, z out of the screen, for a phone held
 *    upright in its natural orientation), in m/s^2, and it points UP when the device is at rest (a phone
 *    lying face up reads +9.8 on z). The screen may be rotated from the natural orientation (an app locked to
 *    landscape is rotated by 90 or 270 degrees): `rotation` is Android's Display.getRotation() (0..3), and
 *    the reading is turned into the SCREEN's axes: x right, y up, z out of the screen.
 *  - Gravity is smoothed (a hand shakes) as a unit direction, `g`.
 *  - "Level" is not "flat on a table": it is the pose held when the game began (or resumed), `n`, the
 *    gravity direction then. Nobody plays lying a phone flat. For half a second after a recentre the pose
 *    still counts as level wherever it goes (the hand settles), and the tilt is zero.
 *  - The tilt is gravity seen in the horizontal plane of the level pose, along the screen's right and up
 *    axes (the up axis is the screen's up taken round the level pose, so it also works for a phone held
 *    upright, or face down above the player's head): x > 0 when the screen's right edge is the low side,
 *    y > 0 when its top edge is. In "g": the sine of the angle from level, 0.5 = 30 degrees. (A phone held
 *    exactly upright is a coin toss: tilting it about its x axis does not tilt anything in the screen's
 *    plane. It keeps the face-up meaning: the top edge toward the player is positive.)
 *
 * Time is passed in (`t`, seconds), never read.
 */
#ifndef ARCADE_ACCEL_H
#define ARCADE_ACCEL_H

#include "arcade/common.h"

#define ACCEL_G 9.80665f     /* m/s^2 in one g */
#define ACCEL_SMOOTH_S 0.06f /* time constant of the gravity smoothing, seconds */
#define ACCEL_SETTLE_S 0.5f  /* after a recentre the level pose follows the hand this long */
#define ACCEL_MAX_STEP_S                                                                                     \
    0.1f                 /* the most one reading counts for in the settling, whatever the silence before it */
#define ACCEL_MIN_G 0.3f /* a reading weaker than this (free fall) is not gravity: ignored */
#define ACCEL_MAX_G 3.0f /* ... and nor is one stronger than this (a knock) */
/* A level pose with gravity this nearly along the screen's x axis (the phone on its side) has no right axis
 * worth the name: it is taken as flat. */
#define ACCEL_MIN_PROJECTION 0.3f
/* A level pose whose screen looks down by more than this (gravity along the screen's normal, out of it) is
 * seen from below: the up axis turns round. A little past upright, so that holding a phone upright keeps the
 * face-up meaning of "up" (the top edge toward the player). */
#define ACCEL_FACE_DOWN 0.15f

typedef struct Accel {
    float g[3];    /* smoothed gravity direction, screen axes (x right, y up, z out of the screen), unit */
    float n[3];    /* the level pose's gravity direction (same axes) */
    float ex[3];   /* the level pose's right axis and ... */
    float ey[3];   /* ... up axis, unit vectors perpendicular to n (computed when the pose locks) */
    bool have;     /* a good reading has arrived */
    bool settling; /* the level pose is still following the hand */
    float settle_left; /* seconds of settling left */
    int rotation;      /* the screen rotation of the last reading (0..3), -1 before the first */
    double last_t;     /* time of the last good reading */
} Accel;

void accel_init(Accel *a);

/* The pose held now is level (a run starts or resumes). The tilt is zero while the hand settles. */
void accel_recentre(Accel *a);

/* One reading: (ax, ay, az) in m/s^2 in the device's axes, `rotation` 0..3 (Android's Display.getRotation()),
 * `t` seconds (any origin, going up). Readings that are not finite, or not about 1 g long, are ignored
 * (false). A change of rotation (the phone was turned round) recentres. True when the reading was used. */
bool accel_feed(Accel *a, float ax, float ay, float az, int rotation, double t);

/* The tilt (see above). False until a reading has arrived (the device may have no accelerometer). While the
 * level pose settles it is true with (0, 0). Each axis is clamped to -1..1. */
bool accel_tilt(const Accel *a, float *x, float *y);

/* How the raw reading maps to the screen's axes (the part of accel_feed that does that, for tests): the
 * gravity direction in screen axes, unit, from a device reading. */
void accel_to_screen(float ax, float ay, float az, int rotation, float out[3]);

#endif /* ARCADE_ACCEL_H */
