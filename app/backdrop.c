/* The live scene behind the hub screens. Two scenes share the slot (see app.h):
 *
 *  - the city (default): the whole Synthwave City game running as a guest of the hub, through the small API
 * in games/synthwave_city/synthwave_city_session.h. A drone tour flies it by itself; when the menu hides,
 *    the player flies it instead;
 *  - the sand: a falling-sand animation (core/sandbox, same engine as games/sandbox). It also holds the
 *    tub: a stone basin on the right. Fill it with sand or water and it opens its drain, fireworks go off
 * over the screen and the hub says so; a few seconds later it is swept and closes, ready for the next fill
 *    (rules: core/vault, docs: docs/DEFERRED.md).
 *
 * Only the scene being shown is stepped, so the tub can never fill up while the city is shown. */
#include <math.h>

#include "app.h"
#include "arcade/fx.h"
#include "arcade/gfx.h"
#include "arcade/rng.h"
#include "arcade/vault.h"
#include "synthwave_city_session.h"

#define BD_W 160
#define BD_H 90
#define BD_CELL 8 /* 160 * 8 = 1280, 90 * 8 = 720 */
#define BD_BRUSH 0

/* The tub interior in sandbox cells: 18 wide, 14 tall, hanging in the open on the right-hand side.
 * It sits clear of the ledges and streams (x 98..135), and the drain below keeps heaps from ever reaching it,
 * so nothing fills it by accident. Everything left of x = 96 is hidden behind the menu panel: keep it empty.
 */
#define VAULT_X 139
#define VAULT_Y 50
#define VAULT_W 18
#define VAULT_H 14

static Sandbox g_sb;
static GfxSandboxView g_view;
static Vault g_vault;
static Rng g_rng;           /* where the next grain of sand / drop of water appears */
static ParticleSystem g_fx; /* the fireworks of a filled tub */
static int g_show_ticks;    /* ticks of fireworks still to come */
static bool g_filled_event; /* the tub was filled and the hub has not said so yet */
static unsigned g_frame;
static BackdropMode g_mode = BACKDROP_CITY;
static bool g_flying; /* city only: the player holds the camera */

/* The fireworks: a burst right above the tub the moment it is full, then one more every FIREWORK_EVERY ticks
 * somewhere in the open right-hand part of the screen (the menu panel covers the left). */
#define FIREWORK_TICKS 150
#define FIREWORK_EVERY 15
#define FIREWORK_SPARKS 46

static void launch_firework(int x, int y) {
    const Color palette[] = {ARC_COL_CYAN, ARC_COL_MAGENTA, ARC_COL_YELLOW, ARC_COL_GREEN, ARC_COL_TEXT};
    Color c = palette[rng_range(&g_rng, 0, (int)ARC_ARRAY_LEN(palette) - 1)];
    fx_burst(&g_fx, (float)x, (float)y, FIREWORK_SPARKS, 250.0f, 1.3f, 3.0f, c.r, c.g, c.b);
}

static void fireworks_step(void) {
    if (g_show_ticks > 0) {
        if (g_show_ticks % FIREWORK_EVERY == 0)
            launch_firework(rng_range(&g_rng, 800, 1240), rng_range(&g_rng, 70, 330));
        g_show_ticks--;
    }
    fx_update(&g_fx, ARC_DT);
}

/* A stone shelf from x0 up to (not including) x1 on row y, with a 2-cell gap every `period` cells (the first
 * gap starts `first_gap` cells in). Sand and water rain through the gaps, so a shelf never builds a tall
 * heap. */
static void build_sieve(int x0, int x1, int y, int period, int first_gap) {
    for (int x = x0; x < x1; x++) {
        int phase = (x - x0 - first_gap + period) % period;
        if (phase >= 2) /* the 2 cells right after `first_gap` stay empty */
            sandbox_set(&g_sb, x, y, EL_STONE);
    }
}

static void build_scene(void) {
    sandbox_clear(&g_sb);
    /* two sieves under the streams: what falls on them piles a little, then drips on to the next one, and
     * whatever reaches the bottom row drains away, so the scene reaches a steady state on its own */
    build_sieve(100, 132, 44, 8, 3);
    build_sieve(98, 136, 76, 9, 5);
    vault_build(&g_sb, &g_vault, VAULT_X, VAULT_Y, VAULT_W, VAULT_H);
}

void backdrop_init(unsigned seed) {
    sandbox_init(&g_sb, BD_W, BD_H, seed);
    rng_seed(&g_rng, seed);
    fx_init(&g_fx, seed ^ 0x5eedu);
    g_show_ticks = 0;
    g_filled_event = false;
    build_scene();
    gfx_sandbox_view_init(&g_view, &g_sb);
    g_frame = 0;
    swc_session_begin(seed); /* the city: same seed, so a smoke run always sees the same one */
    g_mode = BACKDROP_CITY;
    g_flying = false;
}

void backdrop_shutdown(void) {
    swc_session_end();
    gfx_sandbox_view_free(&g_view);
}

/* ---------------------------------------------------------------- which scene is shown */
BackdropMode backdrop_mode(void) {
    return g_mode;
}

void backdrop_set_mode(BackdropMode mode) {
    if (mode == g_mode)
        return;
    if (mode != BACKDROP_CITY)
        backdrop_set_flying(false); /* leaving the city: the camera goes back to the drone */
    g_mode = mode;
    /* a hidden city is not stepped, so its soundtrack would starve: it waits, paused, until it is shown again
     */
    swc_session_pause_audio(mode != BACKDROP_CITY);
}

/* ---------------------------------------------------------------- the city */
void backdrop_set_flying(bool flying) {
    g_flying = flying && g_mode == BACKDROP_CITY;
    swc_session_set_control(g_flying);
}

void backdrop_fly(const ArcadeInput *in) {
    if (g_mode == BACKDROP_CITY)
        swc_session_update(in, ARC_DT);
}

void backdrop_touch_controls(void) {
    if (g_mode == BACKDROP_CITY)
        swc_session_touch_controls();
}

void backdrop_pause_audio(bool paused) {
    swc_session_pause_audio(paused || g_mode != BACKDROP_CITY);
}

void backdrop_toggle_mute(void) {
    swc_session_set_muted(!swc_session_muted());
}

bool backdrop_city_touring(void) {
    return swc_session_touring();
}

bool backdrop_city_grabbed(void) {
    return swc_session_grabbed();
}

void backdrop_city_mouse_free(void) {
    swc_session_mouse_free();
}

/* ---------------------------------------------------------------- the sand */
void backdrop_update(bool paint_sand, bool paint_water, int mouse_x, int mouse_y) {
    if (g_mode == BACKDROP_CITY) {
        swc_session_update(NULL, ARC_DT); /* nobody flies from here: only the drone moves the camera */
        return;
    }
    g_frame++;
    /* single grains at random x positions: reads as falling sand and water instead of a solid ribbon */
    sandbox_paint(&g_sb, rng_range(&g_rng, 104, 119), 2, 0, EL_SAND); /* sand drizzle  */
    if (g_frame % 3 == 0)
        sandbox_paint(&g_sb, rng_range(&g_rng, 106, 121), 2, 0, EL_WATER); /* water trickle */
    if (paint_sand)
        sandbox_paint(&g_sb, mouse_x / BD_CELL, mouse_y / BD_CELL, BD_BRUSH, EL_SAND);
    if (paint_water)
        sandbox_paint(&g_sb, mouse_x / BD_CELL, mouse_y / BD_CELL, BD_BRUSH, EL_WATER);
    sandbox_step(&g_sb);
    if (vault_update(&g_sb, &g_vault)) { /* full: it opens and drains, and this is the reward */
        g_filled_event = true;
        g_show_ticks = FIREWORK_TICKS;
        launch_firework((g_vault.x + g_vault.w / 2) * BD_CELL, (g_vault.y - 5) * BD_CELL);
    }
    fireworks_step();

    /* The bottom row is a drain: whatever reaches it disappears. Material can only pile up on the ledges and
     * in the vault, so the scene reaches a steady state by itself (no heaps, no periodic wipe). */
    for (int x = 0; x < BD_W; x++)
        sandbox_set(&g_sb, x, BD_H - 1, EL_EMPTY);
}

/* The city can be bright right where the hub's small text sits (the player's name, the key hints, the
 * version). A soft shade along the top and bottom edges keeps that text readable without dimming the whole
 * picture. Plain strips, not a gradient quad: the CPU rasteriser does not blend those right (the game's own
 * HUD shade does the same). */
#define SHADE_STRIPS 14
#define SHADE_TOP_H 140
#define SHADE_BOTTOM_H 110

static void draw_edge_shade(void) {
    /* the shade follows the window's edges, not the 16:9 canvas's: the strips start at the real top and
     * bottom (and are as wide as the window) when the window has another shape */
    Rectangle win = arcade_view_bounds();
    int x = (int)floorf(win.x), w = (int)ceilf(win.width) + 1;
    int top = (int)floorf(win.y), bottom = (int)ceilf(win.y + win.height);
    for (int i = 0; i < SHADE_STRIPS; i++) {
        float k = 1.0f - (float)i / (float)SHADE_STRIPS; /* 1 at the screen edge, towards 0 inside */
        int top_h = SHADE_TOP_H / SHADE_STRIPS, bottom_h = SHADE_BOTTOM_H / SHADE_STRIPS;
        DrawRectangle(x, top + i * top_h, w, top_h, Fade(ARC_COL_BG, 0.80f * k * k));
        DrawRectangle(x, bottom - (i + 1) * bottom_h, w, bottom_h, Fade(ARC_COL_BG, 0.88f * k * k));
    }
}

void backdrop_draw(float alpha) {
    if (g_mode == BACKDROP_CITY) {
        swc_session_draw();
        if (alpha <
            1.0f) { /* a hub screen is on top: the sand fades into the dark background, the city too */
            Rectangle win = arcade_view_bounds();
            DrawRectangle((int)floorf(win.x), (int)floorf(win.y), (int)ceilf(win.width) + 1,
                          (int)ceilf(win.height) + 1, Fade(ARC_COL_BG, 1.0f - alpha));
            draw_edge_shade();
        }
        return;
    }
    Rectangle dst = {0.0f, 0.0f, (float)ARC_SCREEN_W, (float)ARC_SCREEN_H};
    gfx_sandbox_view_draw(&g_view, &g_sb, dst, Fade(WHITE, alpha));
    gfx_draw_particles(&g_fx, (Vec2){0.0f, 0.0f});
}

/* ---------------------------------------------------------------- the tub */
bool backdrop_tub_open(void) {
    return g_vault.open;
}

float backdrop_tub_progress(void) {
    return vault_progress(&g_sb, &g_vault);
}

int backdrop_tub_fills(void) {
    return g_vault.fills;
}

bool backdrop_tub_take_filled(void) {
    bool filled = g_filled_event;
    g_filled_event = false;
    return filled;
}

int backdrop_tub_sparks(void) {
    return fx_alive(&g_fx);
}

void backdrop_tub_mouth(int *x, int *y) {
    *x = (g_vault.x + g_vault.w / 2) * BD_CELL;
    *y = (g_vault.y - 4) * BD_CELL; /* a little above the open top, where a hand would hold the water */
}

/* The tub's dressing, on top of the sand (menu only): a pulsing outline and a dashed line at "full enough"
 * while it waits to be filled, a gauge under it, and a caption. */
void backdrop_tub_draw(float t) {
    if (g_mode != BACKDROP_SANDBOX)
        return; /* the tub is part of the sand scene */
    int left = (g_vault.x - 1) * BD_CELL, right = (g_vault.x + g_vault.w + 1) * BD_CELL;
    int top = g_vault.y * BD_CELL, floor_bottom = (g_vault.y + g_vault.h + 1) * BD_CELL;
    int cx = (left + right) / 2;
    float progress = backdrop_tub_progress();
    bool open = g_vault.open;

    if (!open) {
        /* a slow pulse on the outline is the one thing that moves on its own: it says "this is interactive"
         */
        float pulse = 0.5f + 0.5f * sinf(t * 2.2f);
        Rectangle frame = {(float)left - 5.0f, (float)top - 6.0f, (float)(right - left) + 10.0f,
                           (float)(floor_bottom - top) + 12.0f};
        DrawRectangleRoundedLinesEx(frame, 0.08f, 6, 2.0f, Fade(ARC_COL_CYAN, 0.18f + 0.22f * pulse));
        /* dashes mark how full is "full enough" */
        int level_y = (g_vault.y + g_vault.h - (int)((float)g_vault.h * VAULT_OPEN_SHARE)) * BD_CELL;
        for (int x = left + BD_CELL; x < right - BD_CELL; x += 14)
            DrawRectangle(x, level_y, 8, 2, Fade(ARC_COL_CYAN, 0.45f));
    }

    /* the gauge: as full as the tub is; green while the drain is open */
    int gauge_w = right - left - 8, gauge_x = cx - gauge_w / 2, gauge_y = floor_bottom + 14;
    DrawRectangle(gauge_x, gauge_y, gauge_w, 6, Fade(ARC_COL_DIM, 0.35f));
    Color bar = open ? ARC_COL_GREEN : ColorLerp(ARC_COL_CYAN, ARC_COL_YELLOW, progress);
    DrawRectangle(gauge_x, gauge_y, (int)((float)gauge_w * (open ? 1.0f : progress)), 6, bar);

    const char *caption = "fill the tub";
    if (open)
        caption = "full!";
    else if (g_vault.fills > 0)
        caption = TextFormat("filled %d time%s", g_vault.fills, g_vault.fills == 1 ? "" : "s");
    gfx_text_center(caption, cx, floor_bottom + 30, 14, open ? ARC_COL_GREEN : ARC_COL_DIM);
}
