/* Android only (core/CMakeLists.txt adds this file when the NDK toolchain is used). */
#include <android/looper.h>
#include <android/sensor.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <stddef.h>
#include <stdio.h>

#include "gfx_accel.h"
#include "gfx_android.h"
#include "raylib.h"

/* raylib's Android platform defines this ("Add this to header (if apps really need it)") but raylib.h does
 * not declare it. */
struct android_app *GetAndroidApp(void);

const char *gfx_android_files_dir(void) {
    struct android_app *app = GetAndroidApp();
    if (app != NULL && app->activity != NULL && app->activity->internalDataPath != NULL)
        return app->activity->internalDataPath;
    return "";
}

/* ---- the accelerometer ----------------------------------------------------------------------------------
 * The readings come through a looper callback: raylib polls the activity's looper once per frame
 * (ALooper_pollOnce), and a callback registered on that looper (ident ALOOPER_POLL_CALLBACK) is run inside
 * that call, on the game's thread, without raylib ever seeing the event (it only looks at the sources that
 * have an identifier). So the game needs no thread of its own and no lock. */

#define ACCEL_PACKAGE_FALLBACK "io.github.zaxx_q.arcade"
#define ACCEL_RATE_US 16667      /* 60 readings a second, the game's pace (or the sensor's best, if slower) */
#define ACCEL_ROTATION_FRAMES 15 /* how often the screen's rotation is looked at: four times a second */

static const ASensor *accel_sensor;
static ASensorEventQueue *accel_queue;
static bool accel_probed;
static bool accel_wanted;        /* a game asked for the tilt */
static bool accel_active = true; /* the app is in front (raylib runs the game only then) */
static bool accel_running;       /* the sensor is on */
static int accel_rotation;       /* Display.getRotation() as last seen */
static int accel_frames;

/* The app's package name is its process's name (no android:process in the manifest). */
static void package_name(char *out, size_t size) {
    out[0] = '\0';
    FILE *f = fopen("/proc/self/cmdline", "rb");
    if (f != NULL) {
        size_t got = fread(out, 1, size - 1, f);
        out[got] = '\0'; /* the command line is a list of strings ended by NULs: this takes the first */
        fclose(f);
    }
    if (out[0] == '\0')
        snprintf(out, size, "%s", ACCEL_PACKAGE_FALLBACK);
}

static ASensorManager *sensor_manager(void) {
    char package[128];
    package_name(package, sizeof package);
    return ASensorManager_getInstanceForPackage(package);
}

/* True when the last JNI call went well; clears the exception if it did not (an exception left pending makes
 * every next JNI call undefined). */
static bool jni_ok(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return false;
    }
    return true;
}

/* How the screen is turned from the device's natural orientation: Display.getRotation(), 0..3, or -1 when it
 * cannot be asked. (getDefaultDisplay() is deprecated from API 30 but still answers for an activity.) */
static int query_rotation(void) {
    struct android_app *app = GetAndroidApp();
    if (app == NULL || app->activity == NULL || app->activity->vm == NULL || app->activity->clazz == NULL)
        return -1;
    JavaVM *vm = app->activity->vm;
    JNIEnv *env = NULL;
    bool attached = false;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
        if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK)
            return -1;
        attached = true;
    }
    int rotation = -1;
    jobject activity = app->activity->clazz;
    jclass activity_class = (*env)->GetObjectClass(env, activity);
    jmethodID get_window_manager =
        (*env)->GetMethodID(env, activity_class, "getWindowManager", "()Landroid/view/WindowManager;");
    jobject window_manager = NULL;
    if (jni_ok(env) && get_window_manager != NULL) {
        window_manager = (*env)->CallObjectMethod(env, activity, get_window_manager);
        if (!jni_ok(env))
            window_manager = NULL;
    }
    if (window_manager != NULL) {
        jclass wm_class = (*env)->GetObjectClass(env, window_manager);
        jmethodID get_display =
            (*env)->GetMethodID(env, wm_class, "getDefaultDisplay", "()Landroid/view/Display;");
        jobject display = NULL;
        if (jni_ok(env) && get_display != NULL) {
            display = (*env)->CallObjectMethod(env, window_manager, get_display);
            if (!jni_ok(env))
                display = NULL;
        }
        if (display != NULL) {
            jclass display_class = (*env)->GetObjectClass(env, display);
            jmethodID get_rotation = (*env)->GetMethodID(env, display_class, "getRotation", "()I");
            if (jni_ok(env) && get_rotation != NULL) {
                jint r = (*env)->CallIntMethod(env, display, get_rotation);
                if (jni_ok(env) && r >= 0 && r <= 3)
                    rotation = (int)r;
            }
            (*env)->DeleteLocalRef(env, display_class);
            (*env)->DeleteLocalRef(env, display);
        }
        (*env)->DeleteLocalRef(env, wm_class);
        (*env)->DeleteLocalRef(env, window_manager);
    }
    (*env)->DeleteLocalRef(env, activity_class);
    if (attached)
        (*vm)->DetachCurrentThread(vm);
    return rotation;
}

static void refresh_rotation(void) {
    int r = query_rotation();
    if (r < 0) /* cannot ask: a wide screen is a phone on its side */
        r = GetScreenWidth() > GetScreenHeight() ? 1 : 0;
    accel_rotation = r;
}

/* Runs inside ALooper_pollOnce, on the game's thread: every reading that has arrived since the last frame. */
static int on_accel(int fd, int events, void *data) {
    (void)fd;
    (void)events;
    (void)data;
    ASensorEvent ev[16];
    ssize_t n;
    while (accel_queue != NULL && (n = ASensorEventQueue_getEvents(accel_queue, ev, 16)) > 0) {
        for (ssize_t i = 0; i < n; i++) {
            if (ev[i].type != ASENSOR_TYPE_ACCELEROMETER)
                continue;
            gfx_accel_push(ev[i].acceleration.x, ev[i].acceleration.y, ev[i].acceleration.z, accel_rotation,
                           (double)ev[i].timestamp * 1e-9);
        }
    }
    return 1; /* stay registered */
}

static void accel_start(void) {
    if (accel_running || accel_sensor == NULL)
        return;
    if (accel_queue == NULL) {
        ASensorManager *manager = sensor_manager();
        ALooper *looper = ALooper_forThread(); /* the activity's: android_native_app_glue prepared it */
        if (manager == NULL || looper == NULL)
            return;
        accel_queue = ASensorManager_createEventQueue(manager, looper, ALOOPER_POLL_CALLBACK, on_accel, NULL);
        if (accel_queue == NULL)
            return;
    }
    if (ASensorEventQueue_enableSensor(accel_queue, accel_sensor) < 0)
        return;
    int rate = ASensor_getMinDelay(accel_sensor);
    ASensorEventQueue_setEventRate(accel_queue, accel_sensor, rate > ACCEL_RATE_US ? rate : ACCEL_RATE_US);
    accel_running = true;
    accel_frames = 0;
    refresh_rotation();
}

static void accel_stop(void) {
    if (!accel_running)
        return;
    ASensorEventQueue_disableSensor(accel_queue, accel_sensor);
    accel_running = false;
}

/* The sensor runs while a game wants it and the app is in front. */
static void accel_update(void) {
    if (accel_wanted && accel_active)
        accel_start();
    else
        accel_stop();
}

bool gfx_android_accel_present(void) {
    if (!accel_probed) {
        accel_probed = true;
        ASensorManager *manager = sensor_manager();
        accel_sensor =
            manager != NULL ? ASensorManager_getDefaultSensor(manager, ASENSOR_TYPE_ACCELEROMETER) : NULL;
    }
    return accel_sensor != NULL;
}

void gfx_android_accel_enable(bool on) {
    accel_wanted = on;
    accel_update();
}

void gfx_android_accel_frame(void) {
    if (accel_running && ++accel_frames >= ACCEL_ROTATION_FRAMES) {
        accel_frames = 0;
        refresh_rotation();
    }
}

/* ---- the activity's events ------------------------------------------------------------------------- */

/* raylib's own handler of the activity's events */
static void (*raylib_on_cmd)(struct android_app *, int32_t);

/* The activity's events come here first. When the app loses the screen raylib stops polling and blocks until
 * it is back, so the game stands still, but the audio device keeps playing what it already has: silence
 * it. The accelerometer goes off with it (a sensor nobody reads still costs battery, and its readings would
 * wake the blocked loop sixty times a second), and when the app is back the pose held then is level again. */
static void on_cmd(struct android_app *app, int32_t cmd) {
    if (IsAudioDeviceReady()) {
        if (cmd == APP_CMD_PAUSE || cmd == APP_CMD_LOST_FOCUS)
            SetMasterVolume(0.0f);
        else if (cmd == APP_CMD_GAINED_FOCUS)
            SetMasterVolume(1.0f);
    }
    if (cmd == APP_CMD_PAUSE || cmd == APP_CMD_LOST_FOCUS) {
        accel_active = false;
        accel_update();
    } else if (cmd == APP_CMD_GAINED_FOCUS) {
        accel_active = true;
        accel_update();
        gfx_accel_resume();
    }
    if (raylib_on_cmd != NULL)
        raylib_on_cmd(app, cmd);
}

void gfx_android_init(void) {
    struct android_app *app = GetAndroidApp();
    if (app != NULL && app->onAppCmd != on_cmd) {
        raylib_on_cmd = app->onAppCmd;
        app->onAppCmd = on_cmd;
    }
}
