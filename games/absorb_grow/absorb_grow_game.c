/* Absorb and Grow - raylib front-end. All rules live in absorb_grow_logic.c: this file reads the input, calls
 * absorb_grow_step() and draws what the state says. It owns the camera (a zoom that follows your size), the
 * stage colours and the juice (particles, popups, banners, sounds). Nothing here changes a rule. */
#include <stdio.h>
#include <string.h>

#include "absorb_grow_logic.h"
#include "arcade/gfx.h"

#define CENTER_X 640.0f /* you stay here on the screen: the world moves around you */
#define CENTER_Y 378.0f /* the middle of the play area below the 36 px HUD bar */
#define MAX_POPUPS 10
#define DEATH_FRAMES 90 /* the slow-motion tail after the end, in frames */
#define TRAIL_LEN 24
#define MOTES 44
#define BANNER_TIME 3.2f

static absorb_grow_State game; /* big enough to live in static storage, like the other games */

/* ---- stage colours: the water gets darker and stranger the deeper you go ---- */
typedef struct Palette {
    Color bg, grid;
} Palette;

static Palette palette_of(int stage) {
    static const unsigned char P[AG_STAGES][6] = {
        {8, 28, 34, 60, 150, 160},  /* petri dish: clean teal */
        {6, 30, 22, 70, 170, 110},  /* pond: green */
        {26, 12, 36, 170, 90, 190}, /* reef: purple */
        {6, 12, 40, 80, 110, 230},  /* deep sea: blue */
        {16, 4, 12, 210, 60, 80},   /* abyss: near black, red */
    };
    int k = arc_clampi(stage, 0, AG_STAGES - 1);
    Palette p;
    p.bg = gfx_rgba(P[k][0], P[k][1], P[k][2], 255);
    p.grid = gfx_rgba(P[k][3], P[k][4], P[k][5], 255);
    return p;
}

static Color lerp_color(Color a, Color b, float k) {
    return gfx_rgba((int)((float)a.r + ((float)b.r - (float)a.r) * k),
                    (int)((float)a.g + ((float)b.g - (float)a.g) * k),
                    (int)((float)a.b + ((float)b.b - (float)a.b) * k), 255);
}

/* The palette for a smooth stage number such as 1.4 (40% of the way from stage 1 to stage 2). */
static Palette palette_mix(float stage) {
    int lo = (int)stage;
    float k = stage - (float)lo;
    Palette a = palette_of(lo), b = palette_of(lo + 1);
    Palette p;
    p.bg = lerp_color(a.bg, b.bg, k);
    p.grid = lerp_color(a.grid, b.grid, k);
    return p;
}

/* A brighter version of a stage's grid colour, for its name and banner. */
static Color accent_of(int stage) {
    return lerp_color(palette_of(stage).grid, ARC_COL_TEXT, 0.7f);
}

/* ---- what a blob means to you: colour comes from the logic's own rule, so it can never disagree ---- */
static Color relation_color(int rel) {
    switch (rel) {
    case AG_REL_EDIBLE:
        return ARC_COL_GREEN;
    case AG_REL_DANGER:
        return ARC_COL_RED;
    case AG_REL_HURTS:
        return gfx_rgba(255, 150, 40, 255); /* orange */
    default:
        return ARC_COL_YELLOW; /* similar size: harmless */
    }
}

static Color victim_color(int kind) {
    switch (kind) {
    case AG_HUNTER:
        return gfx_rgba(255, 110, 110, 255);
    case AG_APEX:
        return gfx_rgba(255, 190, 90, 255);
    case AG_MAW:
        return ARC_COL_MAGENTA;
    default:
        return gfx_rgba(110, 255, 170, 255);
    }
}

/* ---- front-end only state: things the rules do not care about ---- */
typedef struct Popup {
    Vector2 pos;
    int points, mult;
    float life;
    Color color;
} Popup;

typedef struct Sounds {
    Sound eat[AG_CHAIN_MAX], hurt, dash, stage, win, lose;
    bool on;
} Sounds;

typedef struct Seen { /* the last value of each event counter the front-end reacted to */
    int absorbs, hurts, stages, dashes;
} Seen;

typedef struct View { /* the camera and everything that eases toward a target */
    float zoom;       /* screen px per world unit: follows absorb_grow_zoom() smoothly */
    float palette;    /* the stage number the colours are heading to, eased */
    float pulse;      /* the "gulp": your body swells a little after a swallow */
    float banner;     /* seconds left of the stage banner */
    int banner_stage;
    float flash; /* a white wash when the camera zooms out for a new stage */
    Vec2 trail[TRAIL_LEN];
    int trail_head;
} View;

static void sounds_load(Sounds *snd, bool audio) {
    snd->on = audio;
    if (!audio)
        return;
    static const float notes[AG_CHAIN_MAX] = {392.0f, 440.0f, 494.0f, 554.0f, 622.0f, 698.0f, 784.0f, 880.0f};
    for (int i = 0; i < AG_CHAIN_MAX; i++)
        snd->eat[i] = gfx_make_tone(notes[i], 0.09f, 0.25f); /* the chain climbs a scale */
    snd->hurt = gfx_make_tone(130.0f, 0.25f, 0.4f);
    snd->dash = gfx_make_tone(620.0f, 0.12f, 0.22f);
    snd->stage = gfx_make_tone(520.0f, 0.5f, 0.35f);
    snd->win = gfx_make_tone(880.0f, 0.8f, 0.4f);
    snd->lose = gfx_make_tone(70.0f, 0.8f, 0.55f);
}

static void sounds_free(Sounds *snd) {
    if (!snd->on)
        return;
    for (int i = 0; i < AG_CHAIN_MAX; i++)
        UnloadSound(snd->eat[i]);
    UnloadSound(snd->hurt);
    UnloadSound(snd->dash);
    UnloadSound(snd->stage);
    UnloadSound(snd->win);
    UnloadSound(snd->lose);
}

static void play(const Sounds *snd, Sound s) {
    if (snd->on)
        PlaySound(s);
}

/* ------------------------------------------------------------------------------------------------ */
/* the camera                                                                                       */
/* ------------------------------------------------------------------------------------------------ */

/* World position to screen position: you are always at (CENTER_X, CENTER_Y). */
static Vector2 to_screen(const View *v, Vec2 p, Vec2 shake) {
    Vector2 r = {CENTER_X + (p.x - game.pos.x) * v->zoom + shake.x,
                 CENTER_Y + (p.y - game.pos.y) * v->zoom + shake.y};
    return r;
}

/* ------------------------------------------------------------------------------------------------ */
/* the backdrop: a grid that cross-fades between scales, so the zoom-out is always visible              */
/* ------------------------------------------------------------------------------------------------ */

static void draw_grid_layer(float zoom, float cell, Color col, Vec2 shake) {
    if (col.a == 0 || cell * zoom < 6.0f)
        return;
    Rectangle b = arcade_view_bounds();
    int x0 = (int)floorf((game.pos.x + (b.x - CENTER_X) / zoom) / cell);
    int x1 = (int)ceilf((game.pos.x + (b.x + b.width - CENTER_X) / zoom) / cell);
    int y0 = (int)floorf((game.pos.y + (b.y - CENTER_Y) / zoom) / cell);
    int y1 = (int)ceilf((game.pos.y + (b.y + b.height - CENTER_Y) / zoom) / cell);
    for (int m = x0; m <= x1; m++) {
        float sx = CENTER_X + ((float)m * cell - game.pos.x) * zoom + shake.x;
        DrawLineV((Vector2){sx, 36.0f}, (Vector2){sx, b.y + b.height}, col);
    }
    for (int m = y0; m <= y1; m++) {
        float sy = CENTER_Y + ((float)m * cell - game.pos.y) * zoom + shake.y;
        if (sy >= 36.0f)
            DrawLineV((Vector2){b.x, sy}, (Vector2){b.x + b.width, sy}, col);
    }
}

/* Two grids four times apart: as you zoom out the fine one fades while the coarse one fades in, and the
 * lines you see slide by at a steady spacing (16 to 256 px) however big you are. */
static void draw_grid(const View *v, Color grid, Vec2 shake) {
    float k = -logf(v->zoom) / logf(4.0f); /* how many "4x zoom-outs" you are into the game */
    int n = (int)floorf(k);
    float f = k - (float)n;
    float cell = 64.0f * powf(4.0f, (float)n);
    draw_grid_layer(v->zoom, cell, Fade(grid, 0.2f * (1.0f - f)), shake);
    draw_grid_layer(v->zoom, cell * 4.0f, Fade(grid, 0.2f * (0.35f + 0.65f * f)), shake);
}

/* Tiny specks drifting at different depths (parallax): they make the movement feel alive. */
static void draw_motes(const View *v, Color grid, float t) {
    Rectangle b = arcade_view_bounds();
    float tile_w = b.width + 200.0f, tile_h = b.height + 200.0f;
    for (int i = 0; i < MOTES; i++) {
        float bx = fmodf((float)i * 0.6180339f, 1.0f), by = fmodf((float)i * 0.7548776f, 1.0f);
        float depth =
            0.25f + 0.5f * fmodf((float)i * 0.3141f, 1.0f); /* 0.25 .. 0.75: nearer ones move more */
        float x = fmodf(bx * tile_w - game.pos.x * v->zoom * depth + t * 6.0f * depth, tile_w);
        float y = fmodf(by * tile_h - game.pos.y * v->zoom * depth, tile_h);
        if (x < 0.0f)
            x += tile_w;
        if (y < 0.0f)
            y += tile_h;
        DrawCircleV((Vector2){b.x + x - 100.0f, b.y + y - 100.0f}, 1.2f + 1.8f * depth, Fade(grid, 0.22f));
    }
}

static void draw_backdrop(const View *v, float t, Vec2 shake) {
    Palette p = palette_mix(v->palette);
    gfx_fill_below(0, p.bg);
    draw_motes(v, p.grid, t);
    draw_grid(v, p.grid, shake);
}

/* ------------------------------------------------------------------------------------------------ */
/* drawing blobs                                                                                    */
/* ------------------------------------------------------------------------------------------------ */

/* A filled triangle that always has the winding raylib wants (counter-clockwise on screen). We build every
 * fill from triangles instead of DrawPoly because the headless software renderer used in CI does not paint
 * DrawPoly's fill; lines and circles are fine. */
static void tri(Vector2 a, Vector2 b, Vector2 c, Color color) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f)
        DrawTriangle(a, c, b, color);
    else
        DrawTriangle(a, b, c, color);
}

#define MAX_SHAPE 48

/* The outline of a blob around `c`: a slowly wobbling circle, or a star for a spiky one. Returns the number
 * of points written. `phase` makes every blob wobble out of step with the others. */
static int blob_outline(Vector2 pts[MAX_SHAPE], Vector2 c, float radius, bool spiky, float phase, float t) {
    int n = spiky ? 20 : (int)arc_clampf(10.0f + radius * 0.35f, 12.0f, 40.0f);
    for (int i = 0; i < n; i++) {
        float a = ARC_TAU * (float)i / (float)n;
        float rad = radius;
        if (spiky)
            rad = radius * (i % 2 == 0 ? 1.0f : 0.68f);
        else
            rad = radius *
                  (1.0f + 0.05f * sinf(3.0f * a + t * 2.2f + phase) + 0.025f * sinf(5.0f * a - t * 1.7f));
        pts[i].x = c.x + cosf(a) * rad;
        pts[i].y = c.y + sinf(a) * rad;
    }
    return n;
}

static void draw_shape(const Vector2 *pts, int n, Vector2 c, Color col, float fill_alpha, float thick) {
    for (int i = 0; i < n; i++)
        tri(c, pts[i], pts[(i + 1) % n], Fade(col, fill_alpha));
    for (int i = 0; i < n; i++)
        DrawLineEx(pts[i], pts[(i + 1) % n], thick, col);
}

/* Two eyes on the side of the blob that faces `look_at`: hunters and giants stare at you. */
static void draw_eyes(Vector2 c, float radius, Vector2 look_at, float size, float spread) {
    Vector2 d = {look_at.x - c.x, look_at.y - c.y};
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 0.001f) {
        d.x = 1.0f;
        d.y = 0.0f;
        len = 1.0f;
    }
    d.x /= len;
    d.y /= len;
    Vector2 side = {-d.y, d.x};
    float er = arc_maxf(1.6f, radius * size);
    for (int e = -1; e <= 1; e += 2) {
        Vector2 p = {c.x + d.x * radius * 0.4f + side.x * radius * spread * (float)e,
                     c.y + d.y * radius * 0.4f + side.y * radius * spread * (float)e};
        DrawCircleV(p, er, ARC_COL_TEXT);
        DrawCircleV((Vector2){p.x + d.x * er * 0.4f, p.y + d.y * er * 0.4f}, er * 0.5f, ARC_COL_BG);
    }
}

/* The Maw's teeth: white triangles around its rim, pointing inward. */
static void draw_teeth(Vector2 c, float radius, float t) {
    int n = 14;
    for (int i = 0; i < n; i++) {
        float a = ARC_TAU * (float)i / (float)n + t * 0.15f;
        float da = 0.11f;
        Vector2 p1 = {c.x + cosf(a - da) * radius, c.y + sinf(a - da) * radius};
        Vector2 p2 = {c.x + cosf(a + da) * radius, c.y + sinf(a + da) * radius};
        Vector2 tip = {c.x + cosf(a) * radius * 0.74f, c.y + sinf(a) * radius * 0.74f};
        tri(p1, p2, tip, Fade(ARC_COL_TEXT, 0.85f));
    }
}

static void draw_blob(const ag_Blob *b, const View *v, Vec2 shake, float t) {
    float radius = b->r * v->zoom;
    if (radius < 0.7f)
        return; /* the logic recycles these too: too small to see */
    Vector2 c = to_screen(v, b->pos, shake);
    Rectangle bounds = arcade_view_bounds();
    if (c.x < bounds.x - radius - 8.0f || c.x > bounds.x + bounds.width + radius + 8.0f ||
        c.y < bounds.y - radius - 8.0f || c.y > bounds.y + bounds.height + radius + 8.0f)
        return;
    int rel = absorb_grow_relation(game.r, b);
    Color col = relation_color(rel);
    if (radius < 2.4f) { /* a speck of plankton */
        DrawCircleV(c, arc_maxf(1.0f, radius), Fade(col, 0.9f));
        return;
    }
    float pulse = 1.0f + 0.03f * sinf(t * 2.0f + b->phase);
    radius *= pulse;
    Vector2 pts[MAX_SHAPE];
    int n = blob_outline(pts, c, radius, b->kind == AG_SPIKY, b->phase, t);
    float thick = arc_clampf(radius * 0.05f, 1.5f, 4.0f);
    bool giant = b->kind == AG_APEX || b->kind == AG_MAW;
    if (rel == AG_REL_DANGER && !giant) { /* a soft red halo so threats read from far away */
        DrawCircleV(c, radius * 1.18f, Fade(col, 0.07f));
    }
    draw_shape(pts, n, c, col, giant ? 0.42f : 0.3f, thick);
    if (giant)
        DrawCircleLines((int)c.x, (int)c.y, radius * 0.8f, Fade(col, 0.55f));
    if (b->kind == AG_MAW)
        draw_teeth(c, radius * 0.97f, t);
    if (radius >= 7.0f) {
        Vector2 you = {CENTER_X + shake.x, CENTER_Y + shake.y};
        if (b->kind == AG_HUNTER)
            draw_eyes(c, radius, you, 0.17f, 0.3f);
        else if (giant)
            draw_eyes(c, radius, you, b->kind == AG_MAW ? 0.13f : 0.15f, 0.32f);
        else if (b->kind == AG_PREY)
            draw_eyes(c, radius, you, 0.11f, 0.26f);
    }
}

/* ---- you ---- */

static void draw_player(const View *v, Vec2 shake, float t) {
    float radius = game.r * v->zoom * (1.0f + 0.12f * v->pulse);
    Vector2 c = {CENTER_X + shake.x, CENTER_Y + shake.y};
    float dim = game.over && !game.won ? 0.45f : 1.0f;
    Color col = Fade(ARC_COL_CYAN, dim);
    bool blink = game.invuln > 0.0f && ((int)(t * 18.0f) % 2 == 0);
    if (!blink)
        gfx_glow_circle(c.x, c.y, radius, col);
    Vector2 pts[MAX_SHAPE];
    int n = blob_outline(pts, c, radius, false, 0.0f, t);
    draw_shape(pts, n, c, blink ? ARC_COL_TEXT : col, 0.35f, 2.5f);
    DrawCircleV(c, radius * 0.3f, Fade(ARC_COL_TEXT, 0.22f * dim)); /* the nucleus */
    Vector2 ahead = {c.x + game.dir.x * 100.0f, c.y + game.dir.y * 100.0f};
    if (vec2_len(game.dir) < 0.1f) {
        ahead.x = c.x + 100.0f;
        ahead.y = c.y;
    }
    if (radius >= 7.0f)
        draw_eyes(c, radius, ahead, 0.15f, 0.3f);
}

static void draw_trail(const View *v, Vec2 shake) {
    float radius = game.r * v->zoom;
    for (int i = 0; i < TRAIL_LEN; i++) {
        int idx = (v->trail_head + i) % TRAIL_LEN; /* oldest first */
        float k = (float)(i + 1) / (float)TRAIL_LEN;
        Vector2 p = to_screen(v, v->trail[idx], shake);
        DrawCircleV(p, radius * (0.25f + 0.55f * k), Fade(ARC_COL_CYAN, 0.1f * k));
    }
    if (game.dash_left > 0.0f) { /* speed streaks behind a dash */
        Vector2 c = {CENTER_X + shake.x, CENTER_Y + shake.y};
        for (int i = -2; i <= 2; i++) {
            Vector2 side = {-game.dir.y * (float)i * radius * 0.35f, game.dir.x * (float)i * radius * 0.35f};
            float len = radius * (3.0f + 1.2f * (float)(2 - (i < 0 ? -i : i)));
            Vector2 a = {c.x + side.x, c.y + side.y};
            Vector2 e = {a.x - game.dir.x * len, a.y - game.dir.y * len};
            DrawLineEx(a, e, 2.0f, Fade(ARC_COL_CYAN, 0.45f));
        }
    }
}

/* An arrow on the edge of the screen for every giant that is not in view yet, so the new APEX (and later the
 * Maw) is never a surprise: red = run from it, green = it is yours. */
static void draw_giant_hints(const View *v, Vec2 shake, float t) {
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        const ag_Blob *b = &game.blobs[i];
        if (b->kind != AG_APEX && b->kind != AG_MAW)
            continue;
        Vector2 sp = to_screen(v, b->pos, shake);
        float radius = b->r * v->zoom;
        if (sp.x > -radius && sp.x < ARC_SCREEN_W + radius && sp.y > 36.0f - radius &&
            sp.y < ARC_SCREEN_H + radius)
            continue; /* it is on screen already */
        float dx = sp.x - CENTER_X, dy = sp.y - CENTER_Y;
        float kx = fabsf(dx) > 0.001f ? ((dx > 0.0f ? ARC_SCREEN_W - 40.0f : 40.0f) - CENTER_X) / dx : 1.0e9f;
        float ky = fabsf(dy) > 0.001f ? ((dy > 0.0f ? ARC_SCREEN_H - 70.0f : 84.0f) - CENTER_Y) / dy : 1.0e9f;
        float k = arc_minf(kx, ky);
        Vector2 at = {CENTER_X + dx * k, CENTER_Y + dy * k};
        float len = sqrtf(dx * dx + dy * dy);
        Vector2 d = {dx / len, dy / len};
        Vector2 side = {-d.y, d.x};
        Color col = relation_color(absorb_grow_relation(game.r, b));
        float a = 0.75f + 0.25f * sinf(t * 5.0f);
        tri((Vector2){at.x + d.x * 16.0f, at.y + d.y * 16.0f},
            (Vector2){at.x - d.x * 8.0f + side.x * 11.0f, at.y - d.y * 8.0f + side.y * 11.0f},
            (Vector2){at.x - d.x * 8.0f - side.x * 11.0f, at.y - d.y * 8.0f - side.y * 11.0f}, Fade(col, a));
        gfx_text_center(b->kind == AG_MAW ? "MAW" : "APEX", (int)(at.x - d.x * 34.0f),
                        (int)(at.y - d.y * 30.0f) - 8, 14, Fade(col, a));
    }
}

static void draw_world(const View *v, Vec2 shake, float t) {
    for (int i = 0; i < AG_MAX_BLOBS; i++) /* what you could swallow or ignore: under you */
        if (game.blobs[i].r <= game.r)
            draw_blob(&game.blobs[i], v, shake, t);
    draw_trail(v, shake);
    draw_player(v, shake, t);
    for (int i = 0; i < AG_MAX_BLOBS;
         i++) /* what is bigger than you: over you, so a threat is never hidden */
        if (game.blobs[i].r > game.r)
            draw_blob(&game.blobs[i], v, shake, t);
    draw_giant_hints(v, shake, t);
}

/* ------------------------------------------------------------------------------------------------ */
/* the HUD                                                                                          */
/* ------------------------------------------------------------------------------------------------ */

/* 0..1: how far you are toward the next stage (log scale: every stage is about 2.5x the one before). In the
 * last stage the goal is the Maw: you must be 10% bigger than it. */
static float next_goal(float *goal_r) {
    float lo = game.stage == 0 ? AG_START_R : absorb_grow_stage_radius(game.stage);
    float hi = game.stage + 1 < AG_STAGES ? absorb_grow_stage_radius(game.stage + 1) : lo * 2.0f;
    if (game.stage == AG_STAGES - 1) {
        const ag_Blob *maw = absorb_grow_find(&game, AG_MAW);
        if (maw != NULL)
            hi = maw->r * 1.1f;
    }
    *goal_r = hi;
    return arc_clampf(logf(arc_maxf(game.r, lo) / lo) / logf(hi / lo), 0.0f, 1.0f);
}

static void draw_size_bar(float t) {
    float goal;
    float k = next_goal(&goal);
    bool last = game.stage == AG_STAGES - 1;
    float x = 430.0f, y = 690.0f, w = 380.0f;
    Color col = last && k >= 1.0f ? ARC_COL_GREEN : ARC_COL_CYAN;
    DrawRectangle((int)x - 2, (int)y - 2, (int)w + 4, 14, Fade(ARC_COL_PANEL, 0.9f));
    DrawRectangle((int)x, (int)y, (int)(w * k), 10, col);
    gfx_text("SIZE", (int)x - 52, (int)y - 6, 16, ARC_COL_DIM);
    if (last && k >= 1.0f && !game.over) {
        gfx_text_center("EAT THE MAW!", (int)(x + w / 2.0f), (int)y - 30, 22,
                        Fade(ARC_COL_GREEN, 0.6f + 0.4f * sinf(t * 8.0f)));
    } else if (last) {
        gfx_text("-> MAW", (int)(x + w + 10.0f), (int)y - 6, 16, ARC_COL_DIM);
    } else {
        char buf[32];
        snprintf(buf, sizeof(buf), "-> %s", absorb_grow_stage_name(game.stage + 1));
        gfx_text(buf, (int)(x + w + 10.0f), (int)y - 6, 16, ARC_COL_DIM);
    }
}

static void draw_dash_pip(void) {
    float x = 940.0f, y = 697.0f;
    bool too_small = game.r <= AG_DASH_MIN_R;
    float ready = too_small ? 0.0f : 1.0f - arc_clampf(game.dash_cd / AG_DASH_COOLDOWN, 0.0f, 1.0f);
    DrawCircleV((Vector2){x, y}, 9.0f, Fade(ARC_COL_PANEL, 0.9f));
    DrawCircleV((Vector2){x, y}, 7.0f * ready, ready >= 1.0f ? ARC_COL_CYAN : Fade(ARC_COL_CYAN, 0.5f));
    DrawCircleLines((int)x, (int)y, 9.0f, too_small ? ARC_COL_DIM : ARC_COL_CYAN);
    gfx_text(too_small ? "DASH: grow a little" : "DASH", (int)x + 16, (int)y - 9, 16, ARC_COL_DIM);
}

static void draw_status(float t) {
    char buf[48];
    int secs = (int)ceilf(game.time_left);
    bool low = game.time_left < 30.0f;
    gfx_text(absorb_grow_stage_name(game.stage), 16, 44, 28, accent_of(game.stage));
    snprintf(buf, sizeof(buf), "%d:%02d", secs / 60, secs % 60);
    gfx_text(buf, 16, 76, 24, low && ((int)(t * 4.0f) % 2 == 0) ? ARC_COL_RED : ARC_COL_TEXT);
    if (game.chain >= 2) {
        snprintf(buf, sizeof(buf), "CHAIN x%d", game.chain);
        gfx_text(buf, 16, 106, 22, ARC_COL_YELLOW);
        DrawRectangle(16, 134, (int)(110.0f * game.chain_timer / AG_CHAIN_WINDOW), 5, ARC_COL_YELLOW);
    }
}

static void draw_banner(const View *v) {
    if (v->banner <= 0.0f)
        return;
    float a = arc_minf(1.0f, arc_minf((BANNER_TIME - v->banner) / 0.3f, v->banner / 0.6f));
    char buf[64];
    snprintf(buf, sizeof(buf), "STAGE %d: %s", v->banner_stage + 1, absorb_grow_stage_name(v->banner_stage));
    gfx_band(140, 112, Fade(ARC_COL_BG, 0.55f * a)); /* a dark band keeps the words readable over the blobs */
    gfx_text_center(buf, ARC_SCREEN_W / 2, 150, 56, Fade(accent_of(v->banner_stage), a));
    const char *sub = "swallow what is smaller than you: green is food";
    if (v->banner_stage > 0 && v->banner_stage < AG_STAGES - 1)
        sub = "a bigger blob has arrived at the edge: keep away, then outgrow it";
    else if (v->banner_stage == AG_STAGES - 1)
        sub = "the MAW has arrived: outgrow it and swallow it to win";
    gfx_text_center(sub, ARC_SCREEN_W / 2, 224, 22, Fade(ARC_COL_TEXT, a));
}

static void draw_hint(float t) {
    if (t > 12.0f || game.stage > 0)
        return;
    int y = arcade_touch_ui() ? 636 : 650;
    gfx_band(y - 6, 34, Fade(ARC_COL_BG, 0.5f)); /* readable even when a blob drifts behind the words */
    if (arcade_touch_ui())
        gfx_text_center("stick: move   button: dash   green = eat   red = run   orange spikes hurt",
                        ARC_SCREEN_W / 2, y, 20, ARC_COL_TEXT);
    else
        gfx_text_center("WASD: move   Space: dash   green = eat   red = run   orange spikes hurt",
                        ARC_SCREEN_W / 2, y, 20, ARC_COL_TEXT);
}

static void draw_popups(const Popup *popups) {
    char buf[24];
    for (int i = 0; i < MAX_POPUPS; i++) {
        const Popup *p = &popups[i];
        if (p->life <= 0.0f)
            continue;
        float k = p->life / 0.9f;
        snprintf(buf, sizeof(buf), p->mult > 1 ? "+%d x%d" : "+%d", p->points, p->mult);
        gfx_text_center(buf, (int)p->pos.x, (int)(p->pos.y - (1.0f - k) * 38.0f - 14.0f), 20,
                        Fade(p->color, arc_minf(1.0f, k * 1.6f)));
    }
}

static void draw_end(int dead_frames) {
    float a = arc_minf(1.0f, (float)dead_frames / 20.0f);
    char buf[64];
    gfx_band(140, 112, Fade(ARC_COL_BG, 0.55f * a));
    if (game.won) {
        gfx_text_center("THE MAW IS YOURS!", ARC_SCREEN_W / 2, 150, 60, Fade(ARC_COL_GREEN, a));
        snprintf(buf, sizeof(buf), "%d swallowed   %d s to spare", game.absorbed, (int)game.time_left);
        gfx_text_center(buf, ARC_SCREEN_W / 2, 224, 24, Fade(ARC_COL_TEXT, a));
    } else if (game.time_left <= 0.0f) {
        gfx_text_center("TIME'S UP", ARC_SCREEN_W / 2, 150, 60, Fade(ARC_COL_YELLOW, a));
    } else {
        gfx_text_center("SWALLOWED", ARC_SCREEN_W / 2, 150, 60, Fade(ARC_COL_RED, a));
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* the loop                                                                                         */
/* ------------------------------------------------------------------------------------------------ */

static void add_popup(Popup *popups, Vector2 pos, int points, int mult, Color c) {
    int slot = 0;
    for (int i = 0; i < MAX_POPUPS; i++) { /* the oldest (lowest life) is replaced */
        if (popups[i].life <= 0.0f) {
            slot = i;
            break;
        }
        if (popups[i].life < popups[slot].life)
            slot = i;
    }
    popups[slot].pos = pos;
    popups[slot].points = points;
    popups[slot].mult = mult;
    popups[slot].life = 0.9f;
    popups[slot].color = c;
}

/* Particles live in screen space; when you move, the world slides under them, so they slide too. */
static void shift_particles(ParticleSystem *fx, float dx, float dy) {
    for (int i = 0; i < FX_MAX_PARTICLES; i++) {
        if (fx->p[i].life > 0.0f) {
            fx->p[i].x -= dx;
            fx->p[i].y -= dy;
        }
    }
}

static void gulp_burst(ParticleSystem *fx, const View *v, Vec2 shake) {
    Vector2 at = to_screen(v, game.last_absorb, shake);
    float victim = game.last_absorb_r * v->zoom;
    Color c = victim_color(game.last_absorb_kind);
    int n = (int)arc_clampf(6.0f + victim * 0.9f, 6.0f, 48.0f);
    fx_burst(fx, at.x, at.y, n, arc_clampf(110.0f + victim * 4.0f, 110.0f, 380.0f), 0.55f,
             arc_clampf(1.8f + victim * 0.04f, 1.8f, 5.0f), c.r, c.g, c.b);
}

/* Reacts to the logic's event counters: particles, shake, popups, banner and sounds. */
static void react(Seen *seen, View *v, ParticleSystem *fx, Shake *shake, Popup *popups, const Sounds *snd) {
    Vec2 none = vec2(0.0f, 0.0f);
    if (game.absorb_events != seen->absorbs) {
        seen->absorbs = game.absorb_events;
        gulp_burst(fx, v, none);
        v->pulse = 1.0f;
        Vector2 above = {CENTER_X + (float)(game.absorb_events % 3 - 1) * 105.0f,
                         CENTER_Y - game.r * v->zoom - 6.0f};
        add_popup(popups, above, absorb_grow_swallow_points(game.last_absorb_r, game.chain), game.chain,
                  game.chain >= 4 ? ARC_COL_YELLOW : ARC_COL_TEXT);
        play(snd, snd->eat[arc_clampi(game.chain - 1, 0, AG_CHAIN_MAX - 1)]);
        if (game.last_absorb_kind == AG_APEX || game.last_absorb_kind == AG_MAW)
            shake_start(shake, 12.0f, 0.4f); /* swallowing a giant shakes the screen */
    }
    if (game.hurt_events != seen->hurts) {
        seen->hurts = game.hurt_events;
        fx_burst(fx, CENTER_X, CENTER_Y, 30, 320.0f, 0.5f, 3.5f, 255, 150, 40);
        shake_start(shake, 10.0f, 0.3f);
        play(snd, snd->hurt);
    }
    if (game.stage_events != seen->stages) {
        seen->stages = game.stage_events;
        v->banner = BANNER_TIME;
        v->banner_stage = game.stage;
        v->flash = 1.0f;
        shake_start(shake, 8.0f, 0.4f);
        play(snd, snd->stage);
    }
    if (game.dash_events != seen->dashes) {
        seen->dashes = game.dash_events;
        fx_burst(fx, CENTER_X, CENTER_Y, 14, 200.0f, 0.35f, 2.5f, 0, 229, 255);
        play(snd, snd->dash);
    }
}

static GameResult play_game(const GameContext *ctx) {
    static ParticleSystem fx;
    static Popup popups[MAX_POPUPS];
    static View view;
    Shake shake = {0, 0, 0};
    Rng shake_rng;
    Seen seen = {0, 0, 0, 0};
    Sounds snd;
    memset(&snd, 0, sizeof(snd));
    rng_seed(&shake_rng, ctx->seed + 99u);
    absorb_grow_init(&game, ctx->seed);
    fx_init(&fx, ctx->seed + 5u);
    for (int i = 0; i < MAX_POPUPS; i++)
        popups[i].life = 0.0f;
    memset(&view, 0, sizeof(view));
    view.zoom = absorb_grow_zoom(game.r);
    view.palette = 0.0f;
    view.banner = BANNER_TIME;
    view.banner_stage = 0;
    for (int i = 0; i < TRAIL_LEN; i++)
        view.trail[i] = game.pos;
    sounds_load(&snd, !ctx->headless && arcade_audio_ready());

    arcade_loop_begin(ctx);
    float t = 0.0f;
    int dead_frames = 0;
    bool end_done = false;
    Vec2 prev_pos = game.pos;
    while (arcade_loop_running()) {
        ArcadeInput in;
        arcade_poll(&in);
        absorb_grow_step(&game, &in, ARC_DT);

        /* the camera: the zoom and the colours ease toward what the logic says */
        float ease = 1.0f - expf(-ARC_DT * 3.0f);
        view.zoom += (absorb_grow_zoom(game.r) - view.zoom) * ease;
        view.palette += ((float)game.stage - view.palette) * (1.0f - expf(-ARC_DT * 1.4f));
        view.trail[view.trail_head] = game.pos;
        view.trail_head = (view.trail_head + 1) % TRAIL_LEN;

        react(&seen, &view, &fx, &shake, popups, &snd);
        if (game.over && !end_done) { /* the end: a big burst, a heavy shake and a slow-motion tail */
            end_done = true;
            if (game.won) {
                Vector2 at = to_screen(&view, game.last_absorb, vec2(0.0f, 0.0f));
                for (int i = 0; i < 4; i++)
                    fx_burst(&fx, at.x, at.y, 48, 200.0f + 90.0f * (float)i, 1.0f, 4.5f, 255, 80, 220);
                shake_start(&shake, 16.0f, 0.6f);
                play(&snd, snd.win);
            } else {
                fx_burst(&fx, CENTER_X, CENTER_Y, 60, 380.0f, 1.0f, 4.0f, 0, 229, 255);
                shake_start(&shake, 18.0f, 0.5f);
                play(&snd, snd.lose);
            }
        }

        float fdt = game.over ? ARC_DT * 0.25f : ARC_DT; /* slow motion at the end */
        shift_particles(&fx, (game.pos.x - prev_pos.x) * view.zoom, (game.pos.y - prev_pos.y) * view.zoom);
        prev_pos = game.pos;
        fx_update(&fx, fdt);
        shake_update(&shake, fdt);
        t += fdt;
        view.pulse = arc_maxf(0.0f, view.pulse - ARC_DT * 5.0f);
        view.banner = arc_maxf(0.0f, view.banner - ARC_DT);
        view.flash = arc_maxf(0.0f, view.flash - ARC_DT * 1.6f);
        for (int i = 0; i < MAX_POPUPS; i++)
            popups[i].life = arc_maxf(0.0f, popups[i].life - fdt);

        Vec2 off = shake_offset(&shake, &shake_rng);
        char extra[48];
        snprintf(extra, sizeof(extra), "eaten %d", game.absorbed);
        arcade_frame_begin();
        draw_backdrop(&view, t, off);
        draw_world(&view, off, t);
        gfx_draw_particles(&fx, off);
        if (view.flash > 0.0f)
            gfx_fill_below(36, Fade(ARC_COL_TEXT, 0.18f * view.flash));
        draw_popups(popups);
        draw_banner(&view);
        draw_hint(t);
        draw_status(t);
        draw_size_bar(t);
        draw_dash_pip();
        gfx_hud("ABSORB AND GROW", absorb_grow_score(&game), extra);
        if (game.over)
            draw_end(dead_frames);
        arcade_frame_end();
        if (game.over && ++dead_frames > DEATH_FRAMES)
            break;
    }
    sounds_free(&snd);
    GameResult r;
    r.score = absorb_grow_score(&game);
    r.finished = absorb_grow_is_over(&game);
    return r;
}

const GameDef game_absorb_grow_def = {
    "absorb_grow",
    "Absorb and Grow",
    "Swallow the small, flee the big, outgrow the Maw",
    "WASD move / Space dash / green = eat, red = flee, orange spikes hurt / swallow the Maw to win",
    60,
    play_game};
