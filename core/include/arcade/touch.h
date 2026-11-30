/* Virtual controls for touch screens (Android). Pure C99: no raylib in this file.
 *
 * A phone has no keyboard and no mouse, but every game reads the same ArcadeInput. This module turns the
 * fingers on the glass into the fields the games already know:
 *
 *   stick   (bottom left)   -> move_x / move_y and the one-shot left/right/up/down presses
 *   action  (bottom right)  -> action / action_pressed (Space / Enter)
 *   back    (above the stick)   -> "leave this game" (what Esc does on a computer)
 *   keys    (above the action) -> "show the on-screen keyboard" (the games' hotkeys: P, R, M ...)
 *   soft keys (a column above `keys`) -> up to TOUCH_MAX_KEYS lettered buttons a game asks for ("RUC"): one
 *                              tap = that character typed once, without opening the keyboard
 *   any other finger        -> the pointer: aim_x / aim_y and fire / fire_pressed (the left mouse button)
 *
 * That is the default scheme (TOUCH_SCHEME_STICK). A game whose only moves are "one step left" and "one step
 * right" (a lane game) asks for TOUCH_SCHEME_LEFT_RIGHT: the stick becomes a LEFT button and the action
 * button a RIGHT button, both big and mirrored on the two sides of the screen, where the thumbs rest. They
 * give the same left_pressed / right_pressed as the arrow keys (a tap is a step; two thumbs overlapping do
 * not lose a tap), and move_x = -1 / +1 while held. The pointer works as before, so a game can still read
 * taps.
 *
 * A menu, or any screen that is all taps (a song list, a title screen), asks for TOUCH_SCHEME_POINTER: no
 * stick, no action button, no keyboard button (they would sit on top of the menu and swallow the taps meant
 * for it). Only "back" stays, in the bottom left corner. Every other finger is the pointer.
 *
 * A game that is flown or looked around with the fingers themselves (a camera) asks for TOUCH_SCHEME_FINGERS:
 * no stick and no action button, the whole screen is the fingers'. Up to two fingers are pointers (the first
 * is aim_x / aim_y and the second aim2_x / aim2_y, `touches` says how many), so a game can read a drag, a
 * hold, a second finger and a pinch. "back" stays in the bottom left corner, the keyboard button takes the
 * bottom right corner, and the soft keys stand above it.
 *
 * A game that has a few hotkeys that matter (R = retry, P = pause) asks for them as soft keys. The buttons
 * stand in a column on the right edge, clear of the thumbs' two resting places: above the keyboard button
 * (where it exists), or where it would be on a tap-only screen. A soft key is a button like `back`: it acts
 * when the finger lands, the finger is not a pointer afterwards, and a finger that slides onto it does not
 * press it.
 *
 * A finger belongs to the control it first landed on until it is lifted: a finger that slides out of the
 * stick keeps steering, and a finger that slides onto the action button does not press it. All positions are
 * design units (the 1280 x 720 canvas, see view.h); the raylib side converts window pixels before calling in.
 */
#ifndef ARCADE_TOUCH_H
#define ARCADE_TOUCH_H

#include "arcade/common.h"

#define TOUCH_MAX_POINTS 10 /* fingers followed at once; more are ignored */
#define TOUCH_MAX_KEYS 4    /* soft keys a game can ask for at once */
#define TOUCH_MAX_POINTERS                                                                                   \
    2 /* fingers that are the pointer at once (TOUCH_SCHEME_FINGERS; the others, one) */

typedef struct TouchPoint {
    int id; /* the finger's number: the same finger keeps it from touch down to touch up */
    float x, y;
} TouchPoint;

typedef struct TouchCircle {
    float x, y, r;
} TouchCircle;

typedef enum TouchScheme {
    TOUCH_SCHEME_STICK = 0,  /* stick on the left, action button on the right (what every game starts with) */
    TOUCH_SCHEME_LEFT_RIGHT, /* a left button and a right button; `stick` and `action` are their circles */
    TOUCH_SCHEME_POINTER,    /* taps only: just `back` is a control (the other circles are not used) */
    TOUCH_SCHEME_FINGERS     /* the fingers are the controls: two pointers; back, keys and soft keys only */
} TouchScheme;

typedef struct TouchLayout {
    TouchCircle stick, action, back, keys;
    TouchCircle
        key[TOUCH_MAX_KEYS]; /* the soft keys' places, bottom one first (the first `soft_n` are used) */
} TouchLayout;

/* Places the controls of `scheme` inside the window rectangle left..right, top..bottom (design units; they
 * can reach past the canvas on a window that is wider or taller than 16:9). */
void touch_layout_fit(TouchLayout *l, TouchScheme scheme, float left, float top, float right, float bottom);

typedef enum TouchKind {
    TOUCH_STICK = 1,
    TOUCH_ACTION,
    TOUCH_POINTER,
    TOUCH_SOFTKEY,
    TOUCH_IGNORED
} TouchKind;

typedef struct TouchHold {
    int id;
    TouchKind kind;
    int arg; /* TOUCH_SOFTKEY: which soft key */
} TouchHold;

typedef struct TouchState {
    TouchScheme scheme;
    TouchLayout layout;
    TouchHold hold[TOUCH_MAX_POINTS]; /* the fingers on the glass and what each one is doing */
    int hold_n;
    bool dir[4];                   /* stick direction of the last frame: left, right, up, down */
    float aim_x, aim_y;            /* where the pointer was last (stays when the finger is lifted) */
    float aim2_x, aim2_y;          /* the same for the second pointer */
    float knob_x, knob_y;          /* -1..1: where the stick's knob is, for drawing */
    bool stick_on, action_on;      /* a finger is holding the control, for drawing */
    char soft[TOUCH_MAX_KEYS + 1]; /* the soft keys asked for: the characters they type */
    int soft_n;
    bool soft_on[TOUCH_MAX_KEYS]; /* a finger is holding that soft key, for drawing */
} TouchState;

/* What one frame of touches means. */
typedef struct TouchOut {
    float move_x, move_y; /* -1..1, y grows downwards like the screen */
    bool left_pressed, right_pressed, up_pressed, down_pressed;
    bool action, action_pressed;
    bool back_pressed;
    bool keys_pressed;
    int typed; /* the soft key that was pressed this frame (its character), 0 for none */
    float aim_x, aim_y;
    bool fire, fire_pressed;
    int touches;          /* fingers that are the pointer now: 0, or 1 (2 under TOUCH_SCHEME_FINGERS) */
    float aim2_x, aim2_y; /* the second one, when touches == 2 */
} TouchOut;

void touch_init(TouchState *t);

/* Changes the scheme (the layout is re-fitted by the next touch_layout_fit). Forgets every finger: a thumb
 * that rests on the old stick must not become a button press. */
void touch_set_scheme(TouchState *t, TouchScheme scheme);

/* Sets the soft keys: each printable character of `keys` ("RUC") becomes one button that types it, in
 * order from the bottom of the column up. At most TOUCH_MAX_KEYS (the rest are dropped); "" or NULL for none.
 * A finger that holds a soft key of the old set stays down but is on nothing until it is lifted. Does not
 * touch the scheme: the schemes only decide where the column starts. */
void touch_set_keys(TouchState *t, const char *keys);

/* One frame: `pts` are the fingers on the glass right now (n of them). */
void touch_update(TouchState *t, const TouchPoint *pts, int n, TouchOut *out);

/* Forgets every finger (the controls are hidden, or the screen changed). */
void touch_release_all(TouchState *t);

#endif
