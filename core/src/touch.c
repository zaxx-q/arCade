#include <math.h>
#include <string.h>

#include "arcade/touch.h"

/* ---- layout ------------------------------------------------------------------------------------------- */

#define EDGE 48.0f /* distance from the window edge: clears rounded corners and camera cut-outs */
#define CORNER_GAP                                                                                           \
    34.0f /* the same for the lone back button of a tap-only screen (it must not cover the menu) */
#define STICK_R 84.0f    /* the stick's visible radius (and the two buttons of the left/right scheme) */
#define ACTION_R 64.0f   /* the action button's radius */
#define SMALL_R 28.0f    /* the back and keys buttons */
#define BUTTON_GAP 30.0f /* between the stick / action button and the small button above it */
#define KEY_GAP 18.0f    /* between two soft keys (twice the grab growth keeps their touch areas apart) */
#define STICK_GRAB 1.35f /* a finger landing within this many radii of the stick centre takes the stick */
#define BUTTON_GRAB 1.3f /* the same for the round buttons: a thumb is bigger than the drawing */
#define DEADZONE 0.20f   /* the stick reads 0 closer to the centre than this (fraction of the radius) */
#define DIR_ON 0.50f     /* the stick counts as pushed left/right/up/down beyond this */

void touch_layout_fit(TouchLayout *l, TouchScheme scheme, float left, float top, float right, float bottom) {
    l->stick = (TouchCircle){left + EDGE + STICK_R, bottom - EDGE - STICK_R, STICK_R};
    if (scheme == TOUCH_SCHEME_LEFT_RIGHT) /* the mirror image of the left button */
        l->action = (TouchCircle){right - EDGE - STICK_R, bottom - EDGE - STICK_R, STICK_R};
    else
        l->action = (TouchCircle){right - EDGE - ACTION_R, bottom - EDGE - ACTION_R - 20.0f, ACTION_R};
    /* back and keys sit above the stick and the action button, where the thumbs rest. The top of the screen
     * is the games' (title bar, lives, scores, help text) and stays free. */
    float back_y = l->stick.y - l->stick.r - BUTTON_GAP - SMALL_R;
    float keys_y = l->action.y - l->action.r - BUTTON_GAP - SMALL_R;
    l->back = (TouchCircle){left + EDGE + SMALL_R, arc_maxf(back_y, top + SMALL_R), SMALL_R};
    l->keys = (TouchCircle){right - EDGE - SMALL_R, arc_maxf(keys_y, top + SMALL_R), SMALL_R};
    if (scheme ==
        TOUCH_SCHEME_POINTER) /* nothing else is drawn: back takes the corner, out of a menu's way */
        l->back.y = bottom - CORNER_GAP - SMALL_R;
    if (scheme == TOUCH_SCHEME_FINGERS) {
        /* back and the keyboard sit in the two bottom corners; the fingers have the rest. There is no stick
         * and no action button: their circles shrink to a point under the buttons, out of every test. */
        l->back.y = bottom - CORNER_GAP - SMALL_R;
        l->keys.y = bottom - CORNER_GAP - SMALL_R;
        l->stick = (TouchCircle){l->back.x, l->back.y, 0.0f};
        l->action = (TouchCircle){l->keys.x, l->keys.y, 0.0f};
    }

    /* The soft keys: a column on the right edge, in the keyboard button's line. They start above that button;
     * a tap-only screen has none, so the first soft key takes its place. The thumbs' resting places (the
     * corners, and the top of the screen with the games' own text) stay free. */
    const float pitch = 2.0f * SMALL_R + KEY_GAP;
    const float first =
        scheme == TOUCH_SCHEME_POINTER ? 0.0f : 1.0f; /* FINGERS has the keyboard button too */
    for (int i = 0; i < TOUCH_MAX_KEYS; i++)
        l->key[i] = (TouchCircle){l->keys.x, l->keys.y - ((float)i + first) * pitch, SMALL_R};
}

static bool in_circle(TouchCircle c, float grow, float x, float y) {
    float dx = x - c.x, dy = y - c.y, r = c.r * grow;
    return dx * dx + dy * dy <= r * r;
}

/* ---- state ------------------------------------------------------------------------------------------- */

void touch_init(TouchState *t) {
    memset(t, 0, sizeof(*t));
    touch_layout_fit(&t->layout, t->scheme, 0.0f, 0.0f, (float)ARC_SCREEN_W, (float)ARC_SCREEN_H);
    t->aim_x = (float)ARC_SCREEN_W / 2.0f;
    t->aim_y = (float)ARC_SCREEN_H / 2.0f;
}

void touch_release_all(TouchState *t) {
    t->hold_n = 0;
    memset(t->dir, 0, sizeof(t->dir));
    t->knob_x = t->knob_y = 0.0f;
    t->stick_on = t->action_on = false;
    memset(t->soft_on, 0, sizeof(t->soft_on));
}

void touch_set_keys(TouchState *t, const char *keys) {
    t->soft_n = 0;
    t->soft[0] = '\0';
    for (const char *c = keys; c != NULL && *c != '\0' && t->soft_n < TOUCH_MAX_KEYS; c++)
        if ((unsigned char)*c > ' ' && (unsigned char)*c < 127) /* what ArcadeInput.typed can carry */
            t->soft[t->soft_n++] = *c;
    t->soft[t->soft_n] = '\0';
    memset(t->soft_on, 0, sizeof(t->soft_on));
    for (int i = 0; i < t->hold_n;
         i++) /* a finger on a soft key of the old set is on nothing now, and stays so */
        if (t->hold[i].kind == TOUCH_SOFTKEY)
            t->hold[i].kind = TOUCH_IGNORED;
}

void touch_set_scheme(TouchState *t, TouchScheme scheme) {
    t->scheme = scheme;
    touch_release_all(t);
}

static int find_hold(const TouchState *t, int id) {
    for (int i = 0; i < t->hold_n; i++)
        if (t->hold[i].id == id)
            return i;
    return -1;
}

static int kind_count(const TouchState *t, TouchKind k) {
    int n = 0;
    for (int i = 0; i < t->hold_n; i++)
        if (t->hold[i].kind == k)
            n++;
    return n;
}

static bool kind_held(const TouchState *t, TouchKind k) {
    return kind_count(t, k) > 0;
}

static const TouchPoint *find_point(const TouchPoint *pts, int n, int id) {
    for (int i = 0; i < n; i++)
        if (pts[i].id == id)
            return &pts[i];
    return NULL;
}

/* Forgets the fingers that were lifted since the last frame. */
static void drop_lifted(TouchState *t, const TouchPoint *pts, int n) {
    int kept = 0;
    for (int i = 0; i < t->hold_n; i++)
        if (find_point(pts, n, t->hold[i].id) != NULL)
            t->hold[kept++] = t->hold[i];
    t->hold_n = kept;
}

/* A finger that has just landed: what is it? Fills the "pressed" fields of `out` for buttons and the pointer.
 */
static TouchKind classify_new(const TouchState *t, const TouchPoint *p, TouchOut *out, int *arg) {
    const TouchLayout *l = &t->layout;
    /* the stick and the action button exist in two schemes only; POINTER has no keyboard button either */
    const bool pad = t->scheme == TOUCH_SCHEME_STICK || t->scheme == TOUCH_SCHEME_LEFT_RIGHT;
    const bool has_keys = t->scheme != TOUCH_SCHEME_POINTER;
    const int max_pointers = t->scheme == TOUCH_SCHEME_FINGERS ? TOUCH_MAX_POINTERS : 1;
    if (pad && in_circle(l->stick, STICK_GRAB, p->x, p->y))
        return kind_held(t, TOUCH_STICK) ? TOUCH_IGNORED : TOUCH_STICK;
    if (pad && in_circle(l->action, BUTTON_GRAB, p->x, p->y)) {
        if (kind_held(t, TOUCH_ACTION))
            return TOUCH_IGNORED;
        if (t->scheme == TOUCH_SCHEME_STICK) /* in the left/right scheme it is the right button */
            out->action_pressed = true;
        return TOUCH_ACTION;
    }
    if (in_circle(l->back, BUTTON_GRAB, p->x, p->y)) {
        out->back_pressed = true;
        return TOUCH_IGNORED; /* a button: it acts once, and the finger is no pointer afterwards */
    }
    if (has_keys && in_circle(l->keys, BUTTON_GRAB, p->x, p->y)) {
        out->keys_pressed = true;
        return TOUCH_IGNORED;
    }
    for (int i = 0; i < t->soft_n; i++) /* a soft key works in every scheme */
        if (in_circle(l->key[i], BUTTON_GRAB, p->x, p->y)) {
            out->typed = (unsigned char)t->soft[i];
            *arg = i;
            return TOUCH_SOFTKEY; /* held, so it can be drawn lit; it is no pointer */
        }
    int pointers = kind_count(t, TOUCH_POINTER);
    if (pointers >= max_pointers)
        return TOUCH_IGNORED; /* one pointer is enough (two for the fingers' scheme) */
    if (pointers == 0)
        out->fire_pressed = true; /* a second finger is not another click */
    return TOUCH_POINTER;
}

/* The stick: the finger's offset from the centre, as a fraction of the radius, with a dead zone. */
static void read_stick(TouchState *t, const TouchPoint *p, TouchOut *out) {
    float dx = (p->x - t->layout.stick.x) / t->layout.stick.r;
    float dy = (p->y - t->layout.stick.y) / t->layout.stick.r;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 1.0f) { /* outside the circle: same direction, full push */
        dx /= len;
        dy /= len;
        len = 1.0f;
    }
    t->knob_x = dx;
    t->knob_y = dy;
    if (len < DEADZONE)
        return; /* move_x / move_y stay 0 */
    out->move_x = dx;
    out->move_y = dy;
}

void touch_update(TouchState *t, const TouchPoint *pts, int n, TouchOut *out) {
    memset(out, 0, sizeof(*out));
    if (n > TOUCH_MAX_POINTS)
        n = TOUCH_MAX_POINTS;
    drop_lifted(t, pts, n);

    /* new fingers */
    for (int i = 0; i < n; i++) {
        if (find_hold(t, pts[i].id) >= 0 || t->hold_n >= TOUCH_MAX_POINTS)
            continue;
        int arg = 0;
        t->hold[t->hold_n].id = pts[i].id;
        t->hold[t->hold_n].kind = classify_new(t, &pts[i], out, &arg);
        t->hold[t->hold_n].arg = arg;
        t->hold_n++;
    }

    /* what the fingers that are held say right now */
    t->knob_x = t->knob_y = 0.0f;
    t->stick_on = t->action_on = false;
    memset(t->soft_on, 0, sizeof(t->soft_on));
    out->fire = false;
    int pointer_n = 0; /* the pointers in the order they landed: the first is the pointer, the second aim2 */
    for (int i = 0; i < t->hold_n; i++) {
        const TouchPoint *p = find_point(pts, n, t->hold[i].id);
        if (p == NULL)
            continue;
        switch (t->hold[i].kind) {
        case TOUCH_STICK:
            t->stick_on = true;
            if (t->scheme == TOUCH_SCHEME_STICK)
                read_stick(t, p, out);
            break;
        case TOUCH_ACTION:
            t->action_on = true;
            if (t->scheme == TOUCH_SCHEME_STICK)
                out->action = true;
            break;
        case TOUCH_SOFTKEY:
            if (t->hold[i].arg >= 0 && t->hold[i].arg < t->soft_n)
                t->soft_on[t->hold[i].arg] = true;
            break;
        case TOUCH_POINTER:
            if (pointer_n == 0) {
                t->aim_x = p->x;
                t->aim_y = p->y;
            } else {
                t->aim2_x = p->x;
                t->aim2_y = p->y;
            }
            pointer_n++;
            out->fire = true;
            break;
        default:
            break;
        }
    }
    out->aim_x = t->aim_x;
    out->aim_y = t->aim_y;
    out->aim2_x = t->aim2_x;
    out->aim2_y = t->aim2_y;
    out->touches = pointer_n;

    bool dir[4];
    if (t->scheme == TOUCH_SCHEME_LEFT_RIGHT) {
        /* two buttons: each one steps once when its finger lands, whatever the other one is doing (a plain
         * move_x would cancel out while both thumbs are down and lose the tap of the second) */
        dir[0] = t->stick_on;
        dir[1] = t->action_on;
        dir[2] = dir[3] = false;
        out->move_x = (dir[1] ? 1.0f : 0.0f) - (dir[0] ? 1.0f : 0.0f);
    } else {
        /* one-shot direction presses: the frame the stick crosses the threshold */
        dir[0] = out->move_x < -DIR_ON;
        dir[1] = out->move_x > DIR_ON;
        dir[2] = out->move_y < -DIR_ON;
        dir[3] = out->move_y > DIR_ON;
    }
    out->left_pressed = dir[0] && !t->dir[0];
    out->right_pressed = dir[1] && !t->dir[1];
    out->up_pressed = dir[2] && !t->dir[2];
    out->down_pressed = dir[3] && !t->dir[3];
    memcpy(t->dir, dir, sizeof(dir));
}
