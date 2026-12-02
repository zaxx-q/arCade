/* Internal to core/gfx, Android only: what raylib's Android platform does not do for us. */
#ifndef ARCADE_GFX_ANDROID_H
#define ARCADE_GFX_ANDROID_H

#include <stdbool.h>

/* The app's private folder (/data/user/0/<package>/files): the one place a program may write on Android.
 * Valid from the first line of main(), before the window exists. "" if the activity cannot be reached. */
const char *gfx_android_files_dir(void);

/* After InitWindow: mutes the sound while the app is not in front (raylib stops running the game then, and
 * the sound that was already playing would go on). */
void gfx_android_init(void);

/* The accelerometer (the sensor side of gfx_accel.c). All of it runs on the game's thread: the readings
 * arrive from inside raylib's event polling, through the activity's looper. */
/* True when the device has an accelerometer. */
bool gfx_android_accel_present(void);
/* Starts or stops the readings (they go to gfx_accel_push()). They also stop by themselves while the app is
 * not in front, and start again, if still wanted, when it is. */
void gfx_android_accel_enable(bool on);
/* Once per frame while the tilt is in use: looks at how the screen is turned now. */
void gfx_android_accel_frame(void);

#endif
