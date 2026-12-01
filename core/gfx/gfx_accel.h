/* Internal to core/gfx: the tilt of the device for games (arcade_tilt_*, gfx.h). */
#ifndef ARCADE_GFX_ACCEL_H
#define ARCADE_GFX_ACCEL_H

#include "arcade/common.h"

/* After InitWindow: reads ARCADE_ACCEL_SIM (computers only). */
void gfx_accel_init(void);
/* A game loop starts, or the hub takes over again: the tilt is not in use (the sensor goes off). */
void gfx_accel_reset(void);
/* Once per frame, after EndDrawing: the simulated phone moves, the screen's rotation is looked at. */
void gfx_accel_frame_end(void);

/* From the Android side (the sensor's callback, on the game thread): one reading in the device's axes, in
 * m/s^2, with the screen's rotation (Display.getRotation()) and its time in seconds. */
void gfx_accel_push(float ax, float ay, float az, int rotation, double t);
/* The app came back to the front: the pose held now is level. */
void gfx_accel_resume(void);

#endif
