#include "sandbox_logic.h"

#define BRUSH_MIN 0
#define BRUSH_MAX 12

/* The starter scene: a stone basin holding some water, a steel kettle sitting on a heater (hover over it to
 * watch the temperatures, or press T for the thermal view), and a shelf of soil with three seeds on it. The
 * seeds sprout by themselves and the kettle slowly comes to the boil; everything else is one click away. */
static void build_scene(sbx_State *s) {
    Sandbox *w = &s->world;
    sandbox_clear(w);
    for (int x = 60; x < 140; x++)
        sandbox_set(w, x, 120, EL_STONE);
    for (int y = 100; y < 120; y++) {
        sandbox_set(w, 60, y, EL_STONE);
        sandbox_set(w, 139, y, EL_STONE);
    }
    for (int y = 110; y < 120; y++)
        for (int x = 61; x < 139; x++)
            sandbox_set(w, x, y, EL_WATER);
    for (int x = 190; x < 280; x++)
        sandbox_set(w, x, 150, EL_STONE);
    for (int y = 146; y < 150; y++)
        for (int x = 192; x < 278; x++)
            sandbox_set(w, x, y, EL_SOIL);
    /* the kettle: brick legs keep the floor cool, a heater warms a steel pot of water */
    for (int x = 146; x < 185; x++)
        sandbox_set(w, x, 150, EL_STONE);
    for (int y = 148; y < 150; y++) {
        sandbox_set(w, 152, y, EL_BRICK);
        sandbox_set(w, 153, y, EL_BRICK);
        sandbox_set(w, 176, y, EL_BRICK);
        sandbox_set(w, 177, y, EL_BRICK);
    }
    for (int x = 154; x < 176; x++)
        sandbox_set(w, x, 149, EL_HEATER);
    for (int x = 152; x < 178; x++)
        sandbox_set(w, x, 148, EL_STEEL);
    for (int y = 140; y < 148; y++) {
        sandbox_set(w, 152, y, EL_STEEL);
        sandbox_set(w, 177, y, EL_STEEL);
        for (int x = 153; x < 177; x++)
            if (y >= 141)
                sandbox_set(w, x, y, EL_WATER);
    }
    sandbox_set(w, 205, 145, EL_SEED);
    sandbox_set(w, 233, 145, EL_SEED);
    sandbox_set(w, 261, 145, EL_SEED);
}

void sbx_init(sbx_State *s, unsigned seed) {
    sandbox_init(&s->world, SBX_W, SBX_H, seed);
    s->element = EL_SAND;
    s->element2 = EL_EMPTY;
    s->brush = 3;
    s->paused = false;
    s->pal_hold = false;
    s->pal_hold2 = false;
    s->painted = false;
    s->ticks = 0;
    s->touch = false;
    s->picker_open = false;
    s->confirm = SBX_BTN_NONE;
    s->confirm_t = 0;
    build_scene(s);
}

void sbx_set_touch(sbx_State *s, bool on) {
    s->touch = on;
    s->picker_open = false;
    s->confirm = SBX_BTN_NONE;
    s->confirm_t = 0;
    s->brush = on ? SBX_TOUCH_BRUSH : 3;
}

bool sbx_over_panel(float px, float py) {
    (void)px;
    return py >= (float)(SBX_PAL_Y - SBX_PAL_PAD);
}

bool sbx_probe(const sbx_State *s, float px, float py, ElementId *id, int *temp_c) {
    if (px < 0.0f || py < 0.0f || sbx_over_panel(px, py))
        return false;
    int cx = (int)(px / SBX_CELL), cy = (int)(py / SBX_CELL);
    if (cx < 0 || cy < 0 || cx >= s->world.w || cy >= s->world.h)
        return false;
    *id = sandbox_get(&s->world, cx, cy);
    *temp_c = sandbox_temp(&s->world, cx, cy);
    return true;
}

int sbx_palette_slot_at(float px, float py) {
    float lx = px - (float)SBX_PAL_X, ly = py - (float)SBX_PAL_Y;
    if (lx < 0.0f || ly < 0.0f)
        return -1;
    int col = (int)(lx / (float)SBX_PAL_SLOT_W), row = (int)(ly / (float)SBX_PAL_SLOT_H);
    if (col >= SBX_PAL_COLS || row >= SBX_PAL_ROWS)
        return -1;
    int index = row * SBX_PAL_COLS + col;
    return index < sandbox_palette_count() ? index : -1;
}

/* ---- the touch layout ---------------------------------------------------------------------------------- */

static float touch_button_width(int button) {
    static const float k_w[SBX_BTN_COUNT] = {250.0f, 120.0f, 70.0f, 70.0f, 110.0f, 110.0f, 110.0f, 110.0f};
    return k_w[button];
}

SbxRect sbx_touch_button_rect(int button) {
    SbxRect r = {0.0f, SBX_TB_Y, 0.0f, SBX_TB_H};
    if (button < 0 || button >= SBX_BTN_COUNT)
        return r;
    float x = SBX_TB_X;
    for (int i = 0; i < button; i++) {
        x += touch_button_width(i) + 10.0f;
        if (i == SBX_BTN_BRUSH_DOWN)
            x += SBX_TB_LABEL_W - 10.0f; /* the label sits between - and + */
    }
    r.x = x;
    r.w = touch_button_width(button);
    return r;
}

static bool in_rect(SbxRect r, float px, float py) {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

int sbx_touch_button_at(float px, float py) {
    for (int i = 0; i < SBX_BTN_COUNT; i++)
        if (in_rect(sbx_touch_button_rect(i), px, py))
            return i;
    return SBX_BTN_NONE;
}

SbxRect sbx_picker_slot_rect(int index) {
    float x0 =
        ((float)ARC_SCREEN_W - ((float)SBX_PICK_COLS * (SBX_PICK_W + SBX_PICK_GAP) - SBX_PICK_GAP)) / 2.0f;
    SbxRect r = {x0 + (float)(index % SBX_PICK_COLS) * (SBX_PICK_W + SBX_PICK_GAP),
                 SBX_PICK_Y + (float)(index / SBX_PICK_COLS) * (SBX_PICK_H + SBX_PICK_GAP), SBX_PICK_W,
                 SBX_PICK_H};
    return r;
}

int sbx_picker_slot_at(float px, float py) {
    for (int i = 0; i < sandbox_palette_count(); i++)
        if (in_rect(sbx_picker_slot_rect(i), px, py))
            return i;
    return -1;
}

void sbx_select(sbx_State *s, int palette_index) {
    if (palette_index >= 0 && palette_index < sandbox_palette_count())
        s->element = sandbox_palette_id(palette_index);
}

void sbx_select2(sbx_State *s, int palette_index) {
    if (palette_index >= 0 && palette_index < sandbox_palette_count())
        s->element2 = sandbox_palette_id(palette_index);
}

/* Move the selection by `steps` palette slots, wrapping around. */
static void cycle(sbx_State *s, int steps) {
    int n = sandbox_palette_count();
    int index = sandbox_palette_index(s->element);
    if (index < 0)
        index = 0;
    sbx_select(s, ((index + steps) % n + n) % n);
}

static void handle_keys(sbx_State *s, const ArcadeInput *in) {
    if (in->typed >= '0' && in->typed <= '9')
        sbx_select(s, in->typed - '0'); /* the first row of the palette */
    if (in->typed == ']')
        cycle(s, 1);
    if (in->typed == '[')
        cycle(s, -1);
    if (in->typed == 'x' || in->typed == 'X') { /* swap the two mouse buttons' elements */
        ElementId t = s->element;
        s->element = s->element2;
        s->element2 = t;
    }
    if (in->typed == 'c' || in->typed == 'C')
        sandbox_clear(&s->world);
    if (in->typed == 'r' || in->typed == 'R')
        build_scene(s);
    if (in->typed == 't' || in->typed == 'T')
        s->world.heat_view = !s->world.heat_view; /* thermal view: colours show temperature, not material */
    if (in->typed == '+' || in->typed == '=')
        s->brush = arc_clampi(s->brush + 1, BRUSH_MIN, BRUSH_MAX);
    if (in->typed == '-')
        s->brush = arc_clampi(s->brush - 1, BRUSH_MIN, BRUSH_MAX);
    if (in->wheel != 0)
        cycle(s, in->wheel);
    if (in->action_pressed)
        s->paused = !s->paused;
}

/* A button of the touch bar was pressed. */
static void press_button(sbx_State *s, int button) {
    if (button != s->confirm) { /* any other button calls off a question that is still open */
        s->confirm = SBX_BTN_NONE;
        s->confirm_t = 0;
    }
    switch (button) {
    case SBX_BTN_ELEMENT:
        s->picker_open = true;
        break;
    case SBX_BTN_ERASER:
        if (s->element == EL_EMPTY) { /* back to the material that was in use (sand if there was none) */
            s->element = s->element2 != EL_EMPTY ? s->element2 : EL_SAND;
        } else {
            s->element2 = s->element;
            s->element = EL_EMPTY;
        }
        break;
    case SBX_BTN_BRUSH_DOWN:
        s->brush = arc_clampi(s->brush - 1, BRUSH_MIN, BRUSH_MAX);
        break;
    case SBX_BTN_BRUSH_UP:
        s->brush = arc_clampi(s->brush + 1, BRUSH_MIN, BRUSH_MAX);
        break;
    case SBX_BTN_THERMAL:
        s->world.heat_view = !s->world.heat_view;
        break;
    case SBX_BTN_PAUSE:
        s->paused = !s->paused;
        break;
    case SBX_BTN_CLEAR:
    case SBX_BTN_RESET:
        if (s->confirm == button && s->confirm_t > 0) { /* the second tap */
            if (button == SBX_BTN_CLEAR)
                sandbox_clear(&s->world);
            else
                build_scene(s);
            s->confirm = SBX_BTN_NONE;
            s->confirm_t = 0;
        } else { /* the first one only asks */
            s->confirm = button;
            s->confirm_t = SBX_CONFIRM_FRAMES;
        }
        break;
    default:
        break;
    }
}

/* A finger landed in the touch layout's UI: the picker if it is open, else the bar. Returns true when the
 * press was the UI's, so it must not paint, not even when the finger later drags into the world. */
static bool touch_press(sbx_State *s, const ArcadeInput *in) {
    if (s->picker_open) { /* a chip picks it; a tap anywhere else only closes the picker */
        int slot = sbx_picker_slot_at(in->aim_x, in->aim_y);
        if (slot >= 0)
            sbx_select(s, slot);
        s->picker_open = false;
        return true;
    }
    if (!sbx_over_panel(in->aim_x, in->aim_y))
        return false;
    int button = sbx_touch_button_at(in->aim_x, in->aim_y);
    if (button != SBX_BTN_NONE)
        press_button(s, button);
    return true; /* the gaps between buttons swallow the tap too */
}

void sbx_step(sbx_State *s, const ArcadeInput *in, float dt) {
    (void)dt;
    handle_keys(s, in);
    if (s->confirm_t > 0 && --s->confirm_t == 0)
        s->confirm = SBX_BTN_NONE;
    bool on_panel = sbx_over_panel(in->aim_x, in->aim_y);
    if (s->touch) {
        if (in->fire_pressed && touch_press(s, in))
            s->pal_hold = true;
    } else if (in->fire_pressed && on_panel) {
        sbx_select(s, sbx_palette_slot_at(in->aim_x, in->aim_y));
        s->pal_hold = true;
    }
    if (in->alt_pressed && on_panel && !s->touch) {
        sbx_select2(s, sbx_palette_slot_at(in->aim_x, in->aim_y)); /* right-click a slot: second element */
        s->pal_hold2 = true;
    }
    if (!in->fire)
        s->pal_hold = false;
    if (!in->alt)
        s->pal_hold2 = false;
    int cx = (int)(in->aim_x / SBX_CELL), cy = (int)(in->aim_y / SBX_CELL);
    if (!on_panel) {
        if (in->fire && !s->pal_hold) {
            sandbox_paint(&s->world, cx, cy, s->brush, s->element);
            s->painted = true;
        }
        if (in->alt && !s->pal_hold2) {
            sandbox_paint(&s->world, cx, cy, s->brush, s->element2);
            s->painted = true;
        }
    }
    if (!s->paused) {
        sandbox_step(&s->world);
        s->ticks++;
    }
}

bool sbx_is_over(const sbx_State *s) {
    (void)s;
    return false;
}

bool sbx_painted(const sbx_State *s) {
    return s->painted;
}

int sbx_score(const sbx_State *s) {
    return s->world.w * s->world.h - sandbox_count(&s->world, EL_EMPTY);
}
