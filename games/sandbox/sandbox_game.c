/* Sandbox - raylib front-end. All rules live in sandbox_logic.c. */
#include "arcade/gfx.h"
#include "sandbox_logic.h"

static const char k_hint_touch[] =
    "drag to paint   ELEMENT: choose what to paint   ERASER: wipe   - / +: brush size";
static const char k_hint[] = "0-9 / [ ] / wheel: element   right-click a slot: 2nd element   X: swap   "
                             "+/-: brush   T: thermal   C: clear   R: reset   Space: pause";

/* "Steel  412 C" for the cell under the pointer (the built-in font has no degree sign). */
static const char *probe_text(const sbx_State *s, const ArcadeInput *in) {
    ElementId id;
    int t;
    if (!sbx_probe(s, in->aim_x, in->aim_y, &id, &t))
        return NULL;
    return TextFormat("%s  %d C", id == EL_EMPTY ? "Air" : sandbox_element(id)->name, t);
}

/* A small label next to the pointer, kept inside the window. */
static void draw_probe_tip(const char *text, const ArcadeInput *in) {
    int w = gfx_text_width(text, 16) + 12;
    int x = (int)in->aim_x + 16, y = (int)in->aim_y + 14;
    if (x + w > ARC_SCREEN_W - 4)
        x = (int)in->aim_x - 16 - w;
    if (y + 24 > SBX_H * SBX_CELL)
        y = (int)in->aim_y - 14 - 24;
    DrawRectangle(x, y, w, 24, Fade(ARC_COL_PANEL, 0.9f));
    DrawRectangleLines(x, y, w, 24, Fade(WHITE, 0.25f));
    gfx_text(text, x + 6, y + 4, 16, ARC_COL_TEXT);
}

static void draw_palette(const sbx_State *s, const ArcadeInput *in) {
    gfx_fill_below(SBX_PAL_Y - SBX_PAL_PAD,
                   ARC_COL_PANEL); /* across the whole window, down to its bottom edge */
    int hover = sbx_palette_slot_at(in->aim_x, in->aim_y);
    for (int i = 0; i < sandbox_palette_count(); i++) {
        ElementId id = sandbox_palette_id(i);
        const ElementDef *e = sandbox_element(id);
        int x = SBX_PAL_X + (i % SBX_PAL_COLS) * SBX_PAL_SLOT_W;
        int y = SBX_PAL_Y + (i / SBX_PAL_COLS) * SBX_PAL_SLOT_H;
        if (i == hover)
            DrawRectangle(x, y, SBX_PAL_SLOT_W - 4, SBX_PAL_SLOT_H - 3, Fade(WHITE, 0.10f));
        DrawRectangle(x + 4, y + 3, 16, 16, gfx_rgba(e->r, e->g, e->b, 255));
        /* the right mouse button's element: magenta, inset so both can show on a slot */
        if (s->element2 == id)
            DrawRectangleLines(x + 2, y + 1, SBX_PAL_SLOT_W - 6, SBX_PAL_SLOT_H - 5, ARC_COL_MAGENTA);
        if (s->element == id)
            DrawRectangleLines(x + 1, y, SBX_PAL_SLOT_W - 4, SBX_PAL_SLOT_H - 3, ARC_COL_CYAN);
        const char *label = i < 10 ? TextFormat("%d %s", i, e->name) : e->name; /* row 1 = number keys */
        int size = gfx_text_width(label, 16) > SBX_PAL_SLOT_W - 32 ? 14 : 16;   /* long names shrink to fit */
        bool picked = s->element == id || s->element2 == id;
        gfx_text(label, x + 26, y + 3 + (16 - size) / 2, size, picked ? ARC_COL_TEXT : ARC_COL_DIM);
    }
}

/* ---- the touch layout: a bar of big buttons, and the palette as a grid of chips over the world ----------
 */

static Rectangle rect_of(SbxRect r) {
    Rectangle rec = {r.x, r.y, r.w, r.h};
    return rec;
}

static const char *element_name(ElementId id) {
    return sandbox_element(id)->name;
}

static void draw_button(SbxRect r, const char *label, int size, bool lit, Color accent) {
    Rectangle rec = rect_of(r);
    DrawRectangleRounded(rec, 0.18f, 6, Fade(accent, lit ? 0.30f : 0.10f));
    DrawRectangleRoundedLinesEx(rec, 0.18f, 6, 2.0f, Fade(accent, lit ? 0.95f : 0.50f));
    gfx_text_center(label, (int)(r.x + r.w / 2.0f), (int)(r.y + r.h / 2.0f - (float)size * 0.625f), size,
                    lit ? ARC_COL_TEXT : Fade(ARC_COL_TEXT, 0.85f));
}

static void draw_touch_bar(const sbx_State *s) {
    gfx_fill_below(SBX_PAL_Y - SBX_PAL_PAD, ARC_COL_PANEL);
    const ElementDef *cur = sandbox_element(s->element);
    SbxRect e = sbx_touch_button_rect(SBX_BTN_ELEMENT);
    draw_button(e, "", 24, s->picker_open, ARC_COL_CYAN);
    DrawRectangle((int)e.x + 18, (int)(e.y + e.h / 2.0f - 20.0f), 40, 40,
                  gfx_rgba(cur->r, cur->g, cur->b, 255));
    DrawRectangleLines((int)e.x + 18, (int)(e.y + e.h / 2.0f - 20.0f), 40, 40, Fade(WHITE, 0.5f));
    gfx_text(element_name(s->element), (int)e.x + 72, (int)(e.y + e.h / 2.0f - 26.0f * 0.625f), 26,
             ARC_COL_TEXT);

    draw_button(sbx_touch_button_rect(SBX_BTN_ERASER), "ERASER", 22, s->element == EL_EMPTY, ARC_COL_MAGENTA);
    draw_button(sbx_touch_button_rect(SBX_BTN_BRUSH_DOWN), "-", 40, false, ARC_COL_CYAN);
    draw_button(sbx_touch_button_rect(SBX_BTN_BRUSH_UP), "+", 40, false, ARC_COL_CYAN);
    SbxRect down = sbx_touch_button_rect(SBX_BTN_BRUSH_DOWN);
    gfx_text_center(TextFormat("brush %d", s->brush), (int)(down.x + down.w + SBX_TB_LABEL_W / 2.0f),
                    (int)(down.y + down.h / 2.0f - 20.0f * 0.625f), 20, ARC_COL_DIM);
    draw_button(sbx_touch_button_rect(SBX_BTN_THERMAL), "THERMAL", 20, s->world.heat_view, ARC_COL_CYAN);
    draw_button(sbx_touch_button_rect(SBX_BTN_PAUSE), s->paused ? "PLAY" : "PAUSE", 22, s->paused,
                ARC_COL_CYAN);
    bool ask_clear = s->confirm == SBX_BTN_CLEAR, ask_reset = s->confirm == SBX_BTN_RESET;
    draw_button(sbx_touch_button_rect(SBX_BTN_CLEAR), ask_clear ? "TAP AGAIN" : "CLEAR", ask_clear ? 16 : 22,
                ask_clear, ARC_COL_YELLOW);
    draw_button(sbx_touch_button_rect(SBX_BTN_RESET), ask_reset ? "TAP AGAIN" : "RESET", ask_reset ? 16 : 22,
                ask_reset, ARC_COL_YELLOW);
}

static void draw_picker(const sbx_State *s) {
    DrawRectangle(0, 0, ARC_SCREEN_W, SBX_PAL_Y - SBX_PAL_PAD, Fade(BLACK, 0.62f)); /* the world, dimmed */
    for (int i = 0; i < sandbox_palette_count(); i++) {
        ElementId id = sandbox_palette_id(i);
        const ElementDef *e = sandbox_element(id);
        SbxRect r = sbx_picker_slot_rect(i);
        Rectangle rec = rect_of(r);
        bool picked = s->element == id;
        DrawRectangleRounded(rec, 0.12f, 6, Fade(ARC_COL_PANEL, 0.96f));
        DrawRectangleRoundedLinesEx(rec, 0.12f, 6, picked ? 3.0f : 1.0f,
                                    picked ? ARC_COL_CYAN : Fade(WHITE, 0.25f));
        DrawRectangle((int)(r.x + r.w / 2.0f) - 24, (int)r.y + 14, 48, 48, gfx_rgba(e->r, e->g, e->b, 255));
        DrawRectangleLines((int)(r.x + r.w / 2.0f) - 24, (int)r.y + 14, 48, 48, Fade(WHITE, 0.4f));
        int size = gfx_text_width(e->name, 20) > (int)r.w - 12 ? 16 : 20; /* long names shrink to fit */
        gfx_text_center(e->name, (int)(r.x + r.w / 2.0f), (int)(r.y + r.h - 30.0f), size,
                        picked ? ARC_COL_TEXT : Fade(ARC_COL_TEXT, 0.85f));
    }
}

/* One frame: the world, the brush outline, the HUD, the temperature label and the palette. */
static void draw_frame(const sbx_State *s, GfxSandboxView *view, const ArcadeInput *in) {
    ClearBackground(ARC_COL_BG);
    Rectangle dst = {0.0f, 0.0f, (float)(SBX_W * SBX_CELL), (float)(SBX_H * SBX_CELL)};
    gfx_sandbox_view_draw(view, &s->world, dst, WHITE);
    /* a mouse always has a pointer to outline; a finger only while it is down (and is not on the picker) */
    if (!sbx_over_panel(in->aim_x, in->aim_y) && (!s->touch || (in->fire && !s->picker_open)))
        DrawCircleLines((int)in->aim_x, (int)in->aim_y, ((float)s->brush + 0.5f) * (float)SBX_CELL,
                        Fade(WHITE, 0.45f));
    const char *probe = s->touch ? NULL : probe_text(s, in); /* nothing hovers on a touch screen */
    const char *state =
        TextFormat("%s%s", s->world.heat_view ? "   THERMAL VIEW" : "", s->paused ? "   PAUSED" : "");
    gfx_hud("SANDBOX", sbx_score(s),
            s->touch ? TextFormat("%s   brush %d%s", element_name(s->element), s->brush, state)
                     : TextFormat("L %s   R %s   brush %d%s", element_name(s->element),
                                  element_name(s->element2), s->brush, state));
    gfx_text(s->touch ? k_hint_touch : k_hint, 16, 42, 16, ARC_COL_DIM);
    if (probe != NULL)
        draw_probe_tip(probe, in);
    if (s->touch) {
        draw_touch_bar(s);
        if (s->picker_open)
            draw_picker(s);
    } else {
        draw_palette(s, in);
    }
}

static GameResult play(const GameContext *ctx) {
    static sbx_State s; /* ~400 KB: must not live on the stack */
    static GfxSandboxView view;
    sbx_init(&s, ctx->seed);
    sbx_set_touch(&s, arcade_touch_ui()); /* a phone: a bar of big buttons and a picker, not 40 tiny slots */
    gfx_sandbox_view_init(&view, &s.world);
    arcade_loop_begin(ctx);
    arcade_touch_scheme(TOUCH_SCHEME_POINTER); /* a finger paints: no stick over the world, only Back */
    while (arcade_loop_running()) {
        ArcadeInput in;
        arcade_poll(&in);
        sbx_step(&s, &in, ARC_DT);
        arcade_frame_begin();
        draw_frame(&s, &view, &in);
        arcade_frame_end();
    }
    gfx_sandbox_view_free(&view);
    GameResult r;
    r.score = sbx_score(&s);
    /* there is no game over: leaving ends the run, and the score is the cells filled at that moment (the
     * starter scene already counts, and its plants grow by themselves). Only a run in which the player
     * painted is recorded, so a quick look and Esc does not put the untouched scene on the board. */
    r.finished = sbx_painted(&s);
    return r;
}

const GameDef game_sandbox_def = {"sandbox",
                                  "Sandbox",
                                  "Paint sand, water, fire, lava and uranium and watch it all react",
                                  "left mouse: paint   right mouse: 2nd element (eraser)   0-9 / [ ] / "
                                  "wheel: element   +/-: brush   T: thermal   Space: pause",
                                  90,
                                  play};
