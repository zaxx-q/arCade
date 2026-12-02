/* Sandbox - PURE game logic (no raylib). Owner: Leader
 * A falling-sand toy built on core/sandbox (the same engine animates the hub background).
 * NOTE: functions use the prefix sbx_ because sandbox_* is already taken by the core engine. */
#ifndef SANDBOX_LOGIC_H
#define SANDBOX_LOGIC_H

#include "arcade/common.h"
#include "arcade/input.h"
#include "arcade/sandbox.h"

#define SBX_W 320
#define SBX_H 155
#define SBX_CELL 4 /* 320*4 = 1280, 155*4 = 620: the grid fills the window above the palette panel */

/* The element palette is a grid of clickable slots along the bottom of the window. Slot i holds the i-th
 * visible element (sandbox_palette_id), so the first row is exactly the number keys 0-9. The geometry lives
 * here, not in the drawing code, so clicks can be tested without raylib. */
#define SBX_PAL_COLS 10
#define SBX_PAL_ROWS 4
#define SBX_PAL_SLOT_W 124
#define SBX_PAL_SLOT_H 23
#define SBX_PAL_PAD 6
#define SBX_PAL_X ((ARC_SCREEN_W - SBX_PAL_COLS * SBX_PAL_SLOT_W) / 2)
#define SBX_PAL_Y (SBX_H * SBX_CELL + SBX_PAL_PAD) /* the panel starts right where the world ends */

/* ---- the touch layout (a phone) -----------------------------------------------------------------------
 * The desktop palette is 40 slots of 124 x 23 units: fine for a mouse, about 2 mm tall under a finger. On a
 * touch screen the panel is a bar of big buttons instead, and the palette is a grid of big chips that opens
 * over the world when the ELEMENT button is tapped. Everything is plain geometry here, so it is tested
 * without raylib; the front-end draws exactly these rectangles. The panel keeps the desktop's place (y >=
 * 620), so the world stays the same size. A button needs a finger landing on it: dragging in from the world
 * does nothing, and a press that starts on a button never paints. */
typedef struct SbxRect {
    float x, y, w, h;
} SbxRect;

typedef enum SbxButton {
    SBX_BTN_NONE = -1,
    SBX_BTN_ELEMENT, /* opens the palette; shows what is being painted */
    SBX_BTN_ERASER,  /* the eraser, and back to the material that was in use */
    SBX_BTN_BRUSH_DOWN,
    SBX_BTN_BRUSH_UP,
    SBX_BTN_THERMAL,
    SBX_BTN_PAUSE,
    SBX_BTN_CLEAR, /* these two need a second tap within SBX_CONFIRM_FRAMES: a stray finger must not wipe it
                    */
    SBX_BTN_RESET,
    SBX_BTN_COUNT
} SbxButton;

#define SBX_TB_X 140.0f /* the bar starts right of the Back button's corner */
#define SBX_TB_Y 630.0f
#define SBX_TB_H 80.0f
#define SBX_TB_LABEL_W 90.0f /* the "brush 6" label between the two brush buttons */
#define SBX_PICK_COLS 8
#define SBX_PICK_W 132.0f
#define SBX_PICK_H 104.0f
#define SBX_PICK_GAP 6.0f
#define SBX_PICK_Y 46.0f  /* below the title bar and the hint line */
#define SBX_TOUCH_BRUSH 6 /* a finger is wider than a mouse pointer */
#define SBX_CONFIRM_FRAMES (2 * ARC_FPS)

SbxRect sbx_touch_button_rect(int button);
int sbx_touch_button_at(float px, float py); /* an SbxButton, or SBX_BTN_NONE */
SbxRect sbx_picker_slot_rect(int index);     /* palette slot `index` in the picker grid */
int sbx_picker_slot_at(float px, float py);  /* palette index under the pointer, or -1 */

typedef struct sbx_State {
    Sandbox world;
    ElementId element;  /* what the left mouse button paints (never a hidden element) */
    ElementId element2; /* what the right mouse button paints: the eraser until another one is assigned */
    int brush;          /* brush radius in cells */
    bool paused;
    bool pal_hold;  /* the left press started on the palette: it must not paint when dragged onto the world */
    bool pal_hold2; /* the same for the right button */
    bool painted;   /* the player has put (or erased) something in the world since the sandbox opened */
    unsigned ticks;
    bool touch;       /* the touch layout: a bar of big buttons and a picker instead of the 40-slot palette */
    bool picker_open; /* touch: the palette grid is open over the world */
    int confirm;      /* touch: the SbxButton armed for a second tap (CLEAR or RESET), or SBX_BTN_NONE */
    int confirm_t;    /* frames left to confirm it */
} sbx_State;

void sbx_init(sbx_State *s, unsigned seed);
void sbx_set_touch(sbx_State *s, bool on); /* the touch layout on or off; call once after sbx_init */
void sbx_step(sbx_State *s, const ArcadeInput *in, float dt);
bool sbx_is_over(const sbx_State *s); /* a sandbox never ends: always false */
bool sbx_painted(
    const sbx_State *s); /* did the player paint anything? A run that did not has no score worth recording */
int sbx_score(
    const sbx_State *s); /* number of non-empty cells (the score; recorded when the player leaves) */

/* Palette helpers. Pointer positions are in window pixels. */
bool sbx_over_panel(float px, float py);           /* is the pointer on the palette panel? */
int sbx_palette_slot_at(float px, float py);       /* palette index under the pointer, or -1 */
void sbx_select(sbx_State *s, int palette_index);  /* left mouse: ignores out-of-range indices */
void sbx_select2(sbx_State *s, int palette_index); /* right mouse: the same for the second slot */

/* What is under the pointer: the element and its temperature in degrees Celsius. False when the pointer is
 * not over the world (on the palette, or outside the window). Empty space reports EL_EMPTY at the air
 * temperature. */
bool sbx_probe(const sbx_State *s, float px, float py, ElementId *id, int *temp_c);

#endif
