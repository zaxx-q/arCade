/* Echo Maze - raylib front-end. All rules live in echo_maze_logic.c: this file reads the input, calls
 * echo_maze_step() and draws what the state says. The screen is black; the only things you see are the walls
 * a ping has lit (and the dim map your memory keeps), a pulsing green exit, yellow batteries, and red blips
 * of the hunters a ping caught. The juice (particles, shake, sounds, banners) lives here too. No rule is
 * decided in this file. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "arcade/gfx.h"
#include "echo_maze_logic.h"

#define MAX_RIPPLES 16
#define MAX_POPUPS 4
#define RIPPLE_TIME 0.8f /* seconds a footstep ripple lives */
#define BANNER_TIME 3.6f
#define END_FRAMES 170 /* how long the end screen stays, in frames */

static echo_maze_State game; /* in static storage, like the other games */
static Vector2 g_off;        /* this frame's screen shake: added to everything in the maze layer */

/* ------------------------------------------------------------------------------------------------ */
/* sounds: short synthesised tones, loaded once (never in smoke runs or without a sound device)      */
/* ------------------------------------------------------------------------------------------------ */
typedef struct Sounds {
    bool on;
    Sound ping, denied, battery, step, beat, alarm, caught, clear, win, lose;
} Sounds;

static void sounds_load(Sounds *snd, bool audio) {
    snd->on = audio;
    if (!audio)
        return;
    snd->ping = gfx_make_tone(760.0f, 0.35f, 0.35f);
    snd->denied = gfx_make_tone(150.0f, 0.07f, 0.3f); /* the dead click */
    snd->battery = gfx_make_tone(1040.0f, 0.18f, 0.3f);
    snd->step = gfx_make_tone(85.0f, 0.09f, 0.5f);
    snd->beat = gfx_make_tone(58.0f, 0.12f, 0.6f);
    snd->alarm = gfx_make_tone(310.0f, 0.22f, 0.35f);
    snd->caught = gfx_make_tone(100.0f, 0.55f, 0.55f);
    snd->clear = gfx_make_tone(660.0f, 0.6f, 0.35f);
    snd->win = gfx_make_tone(880.0f, 0.9f, 0.4f);
    snd->lose = gfx_make_tone(64.0f, 0.9f, 0.55f);
}

static void sounds_free(Sounds *snd) {
    if (!snd->on)
        return;
    UnloadSound(snd->ping);
    UnloadSound(snd->denied);
    UnloadSound(snd->battery);
    UnloadSound(snd->step);
    UnloadSound(snd->beat);
    UnloadSound(snd->alarm);
    UnloadSound(snd->caught);
    UnloadSound(snd->clear);
    UnloadSound(snd->win);
    UnloadSound(snd->lose);
}

static void play(const Sounds *snd, Sound s, float volume) {
    if (!snd->on)
        return;
    SetSoundVolume(s, volume);
    PlaySound(s);
}

/* ------------------------------------------------------------------------------------------------ */
/* what the front-end remembers between frames                                                      */
/* ------------------------------------------------------------------------------------------------ */
typedef struct Ripple { /* a hunter's footstep: a red ring that grows and fades */
    Vec2 pos;
    float age; /* seconds; < 0 = unused */
} Ripple;

typedef struct Popup { /* "+2" floating up from a battery */
    Vec2 pos;
    float life;
    char text[16];
} Popup;

typedef struct Seen { /* the last value of each event counter the front-end reacted to */
    int pings, denied, batteries, caught, levels;
    int state[EM_MAX_HUNTERS]; /* each hunter's previous state: a new CHASE sounds the alarm */
    int steps[EM_MAX_HUNTERS]; /* each hunter's footstep counter */
} Seen;

typedef struct View {
    float banner;   /* seconds left of the level banner */
    float red;      /* a red wash after being caught, fades out */
    float deny;     /* the charge pips flash red after a dead click */
    float beat;     /* time since the last heartbeat */
    float beat_dub; /* the second, softer thump of a heartbeat */
    float pulse;    /* the screen edges flash red with each heartbeat */
    float clear;    /* a soft green wash after finishing a level */
    Ripple ripples[MAX_RIPPLES];
    Popup popups[MAX_POPUPS];
} View;

/* ------------------------------------------------------------------------------------------------ */
/* drawing primitives that add the screen shake                                                     */
/* ------------------------------------------------------------------------------------------------ */
static void glow(Vec2 c, float r, Color col) {
    gfx_glow_circle(c.x + g_off.x, c.y + g_off.y, r, col);
}

static void ring(Vec2 c, float r, Color col) {
    DrawCircleLines((int)(c.x + g_off.x), (int)(c.y + g_off.y), r, col);
}

static void line(float x1, float y1, float x2, float y2, float thick, Color col) {
    DrawLineEx((Vector2){x1 + g_off.x, y1 + g_off.y}, (Vector2){x2 + g_off.x, y2 + g_off.y}, thick, col);
}

static Color blue_memory(void) {
    return gfx_rgba(70, 120, 210, 255);
}

/* ------------------------------------------------------------------------------------------------ */
/* the maze                                                                                         */
/* ------------------------------------------------------------------------------------------------ */

/* The bright edge of a wall tile: only the sides that face a floor tile, like light on a real surface. */
static void draw_wall_edges(int x, int y, float alpha, Color c) {
    float px = game.ox + (float)x * EM_TILE, py = game.oy + (float)y * EM_TILE;
    Color col = Fade(c, alpha);
    if (!echo_maze_is_wall(&game, x, y - 1))
        line(px, py, px + EM_TILE, py, 2.0f, col);
    if (!echo_maze_is_wall(&game, x, y + 1))
        line(px, py + EM_TILE, px + EM_TILE, py + EM_TILE, 2.0f, col);
    if (!echo_maze_is_wall(&game, x - 1, y))
        line(px, py, px, py + EM_TILE, 2.0f, col);
    if (!echo_maze_is_wall(&game, x + 1, y))
        line(px + EM_TILE, py, px + EM_TILE, py + EM_TILE, 2.0f, col);
}

/* Walls: a lit wall glows cyan and flickers; a wall only remembered is a faint blue. */
static void draw_walls(float t) {
    for (int y = 0; y < game.mh; y++)
        for (int x = 0; x < game.mw; x++) {
            if (!game.wall[y][x])
                continue;
            float k = game.reveal[y][x] / EM_REVEAL_TIME; /* 1 = just lit, 0 = dark again */
            bool remembered = game.seen[y][x] != 0;
            if (k <= 0.0f && !remembered)
                continue;
            float flick = 0.82f + 0.18f * sinf(t * 19.0f + (float)(x * 7 + y * 13));
            Rectangle r = {game.ox + (float)x * EM_TILE + g_off.x, game.oy + (float)y * EM_TILE + g_off.y,
                           EM_TILE, EM_TILE};
            if (k > 0.0f) {
                DrawRectangleRec(r, Fade(ARC_COL_CYAN, 0.08f + 0.34f * k));
                draw_wall_edges(x, y, arc_minf(1.0f, 0.30f + 0.70f * k * flick), ARC_COL_CYAN);
            } else {
                DrawRectangleRec(r, Fade(blue_memory(), 0.07f));
                draw_wall_edges(x, y, 0.34f, blue_memory());
            }
        }
}

static void draw_exit(float t) {
    Vec2 e = echo_maze_tile_center(&game, game.exit_tx, game.exit_ty);
    float lit = game.exit_glow / EM_REVEAL_TIME;
    float a = arc_maxf(lit, game.exit_near ? 0.8f : (game.exit_seen ? 0.32f : 0.0f));
    if (a <= 0.0f)
        return;
    float pulse = 0.5f + 0.5f * sinf(t * 4.0f);
    glow(e, 11.0f + 4.0f * pulse, Fade(ARC_COL_GREEN, a));
    ring(e, 15.0f + 9.0f * pulse, Fade(ARC_COL_GREEN, 0.8f * a * (1.0f - pulse * 0.6f)));
    ring(e, 9.0f, Fade(ARC_COL_GREEN, a));
}

static void draw_battery_icon(Vec2 c, Color col) {
    DrawRectangleLinesEx((Rectangle){c.x - 8.0f + g_off.x, c.y - 5.0f + g_off.y, 15.0f, 10.0f}, 2.0f, col);
    DrawRectangle((int)(c.x + 7.0f + g_off.x), (int)(c.y - 2.0f + g_off.y), 3, 4, col);
    DrawRectangle((int)(c.x - 5.0f + g_off.x), (int)(c.y - 2.0f + g_off.y), 8, 4, col);
}

static void draw_items(float t) {
    for (int i = 0; i < game.item_count; i++) {
        const echo_maze_Item *it = &game.items[i];
        if (it->taken)
            continue;
        float pulse = 0.5f + 0.5f * sinf(t * 6.0f + (float)i);
        float a = arc_maxf(it->glow / EM_REVEAL_TIME,
                           it->glint ? 0.55f + 0.35f * pulse : (it->seen ? 0.28f : 0.0f));
        if (a <= 0.0f)
            continue;
        Vec2 c = echo_maze_tile_center(&game, it->tx, it->ty);
        glow(c, 9.0f + 3.0f * pulse, Fade(ARC_COL_YELLOW, a * 0.7f));
        draw_battery_icon(c, Fade(ARC_COL_YELLOW, a));
    }
}

/* The red "!" over a hunter that just noticed you, and a ring that shrinks toward it. Drawn with shapes: the
 * thin font made a text "!" hard to see. */
static void draw_alert_mark(Vec2 pos, float k, float t) {
    float x = pos.x + g_off.x, y = pos.y - 46.0f + 3.0f * sinf(t * 30.0f) + g_off.y;
    glow(pos, 16.0f, Fade(ARC_COL_RED, 0.6f));
    ring(pos, 14.0f + 30.0f * k, Fade(ARC_COL_RED, 0.85f));
    DrawRectangle((int)x - 4, (int)y - 16, 8, 22, ARC_COL_RED);
    DrawCircle((int)x, (int)y + 16, 5.0f, ARC_COL_RED);
}

/* A hunter is only drawn while a ping's blip lasts (red, with two eyes), or for the moment it notices you. */
static void draw_hunters(float t) {
    for (int i = 0; i < game.hunter_count; i++) {
        const echo_maze_Hunter *h = &game.hunters[i];
        float a = h->blip / EM_BLIP_TIME;
        if (a > 0.0f) {
            glow(h->pos, 12.0f, Fade(ARC_COL_RED, 0.55f * a));
            DrawCircle((int)(h->pos.x + g_off.x), (int)(h->pos.y + g_off.y), 7.0f,
                       Fade(ARC_COL_RED, 0.8f * a));
            float look = (game.player.x < h->pos.x) ? -1.5f : 1.5f; /* the eyes turn toward you */
            DrawCircle((int)(h->pos.x - 3.5f + look + g_off.x), (int)(h->pos.y - 2.0f + g_off.y), 2.0f,
                       Fade(ARC_COL_TEXT, a));
            DrawCircle((int)(h->pos.x + 3.5f + look + g_off.x), (int)(h->pos.y - 2.0f + g_off.y), 2.0f,
                       Fade(ARC_COL_TEXT, a));
        }
        if (h->windup > 0.0f) /* "it noticed you!" */
            draw_alert_mark(h->pos, h->windup / EM_NOTICE_DELAY, t);
    }
}

static void draw_ripples(const View *v) {
    for (int i = 0; i < MAX_RIPPLES; i++) {
        const Ripple *r = &v->ripples[i];
        if (r->age < 0.0f)
            continue;
        float k = r->age / RIPPLE_TIME;
        Color c = Fade(gfx_rgba(255, 90, 70, 255), 0.95f * (1.0f - k));
        for (int j = 0; j < 3; j++)
            ring(r->pos, 5.0f + 62.0f * k + (float)j, c);
    }
}

/* The sonar ring: three thin rings and a soft flash where it started. */
static void draw_ping(void) {
    if (!game.pinging)
        return;
    float fade = 0.4f + 0.6f * (1.0f - game.ping_r / EM_PING_RANGE); /* dims, but stays visible to the edge */
    if (game.ping_r < 140.0f)
        glow(game.ping_origin, 10.0f + game.ping_r * 0.12f,
             Fade(ARC_COL_CYAN, 0.35f * (1.0f - game.ping_r / 140.0f)));
    for (int i = 0; i < 3; i++) {
        float r = game.ping_r - (float)i * 5.0f;
        if (r <= 0.0f)
            continue;
        Color c = Fade(ARC_COL_CYAN, (0.85f - 0.25f * (float)i) * fade);
        ring(game.ping_origin, r, c);
        ring(game.ping_origin, r + 1.0f, c);
    }
}

static void draw_player(float t) {
    float a = 1.0f;
    if (game.invuln > 0.0f)
        a = ((int)(t * 12.0f) % 2 == 0) ? 0.35f : 1.0f; /* blinks while it cannot be caught */
    if (game.ping_cooldown > 0.0f)                      /* a ring that closes while the sonar recharges */
        ring(game.player, 9.0f + 9.0f * (game.ping_cooldown / EM_PING_COOLDOWN),
             Fade(ARC_COL_CYAN, 0.35f * a));
    glow(game.player, 6.0f, Fade(ARC_COL_TEXT, a));
}

/* Dark edges, and a red pulse in them when a hunter is near (the heartbeat). */
static void draw_vignette(const View *v) {
    Color dark = Fade(BLACK, 0.78f), none = Fade(BLACK, 0.0f);
    float side = 150.0f, band = 110.0f;
    DrawRectangleGradientV(0, 36, ARC_SCREEN_W, (int)band, dark, none);
    DrawRectangleGradientV(0, ARC_SCREEN_H - (int)band, ARC_SCREEN_W, (int)band, none, dark);
    DrawRectangleGradientEx((Rectangle){0, 36, side, ARC_SCREEN_H - 36}, dark, dark, none, none);
    DrawRectangleGradientEx((Rectangle){ARC_SCREEN_W - side, 36, side, ARC_SCREEN_H - 36}, none, none, dark,
                            dark);
    float p = arc_clampf(v->pulse, 0.0f, 1.0f);
    if (p > 0.0f) {
        Color red = Fade(ARC_COL_RED, 0.32f * p);
        Color clear = Fade(ARC_COL_RED, 0.0f);
        DrawRectangleGradientV(0, 36, ARC_SCREEN_W, 150, red, clear);
        DrawRectangleGradientV(0, ARC_SCREEN_H - 150, ARC_SCREEN_W, 150, clear, red);
        DrawRectangleGradientEx((Rectangle){0, 36, 200, ARC_SCREEN_H - 36}, red, red, clear, clear);
        DrawRectangleGradientEx((Rectangle){ARC_SCREEN_W - 200, 36, 200, ARC_SCREEN_H - 36}, clear, clear,
                                red, red);
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* the status panel, banners and hints                                                              */
/* ------------------------------------------------------------------------------------------------ */
/* The sonar battery: 9 slots. Yellow = a charge; it blinks red when only one is left. */
static void draw_pips(const View *v, float t) {
    int x = 790, y = 9;
    bool low = game.charges <= 1;
    bool blink = ((int)(t * 4.0f) % 2 == 0);
    for (int i = 0; i < EM_MAX_CHARGES; i++) {
        Rectangle r = {(float)(x + i * 13), (float)y, 9.0f, 18.0f};
        if (i < game.charges) {
            DrawRectangleRec(r, (low && blink) ? ARC_COL_RED : ARC_COL_YELLOW);
        } else {
            bool alarm = (game.charges == 0 || v->deny > 0.0f);
            DrawRectangleLinesEx(r, 1.0f, alarm ? Fade(ARC_COL_RED, 0.7f) : Fade(ARC_COL_DIM, 0.5f));
        }
    }
    if (game.charges == 0) {
        char buf[40];
        snprintf(buf, sizeof(buf), "NO CHARGE  +1 in %ds", (int)ceilf(EM_TRICKLE_TIME - game.trickle));
        gfx_text(buf, x + EM_MAX_CHARGES * 13 + 8, 10, 16, Fade(ARC_COL_RED, blink ? 1.0f : 0.6f));
    }
}

/* Lives: filled red dots, empty ones are outlines. */
static void draw_lives(void) {
    for (int i = 0; i < EM_MAX_LIVES; i++) {
        int cx = 346 + i * 20, cy = 19;
        if (i < game.lives)
            DrawCircle(cx, cy, 6.0f, ARC_COL_RED);
        else
            DrawCircleLines(cx, cy, 6.0f, Fade(ARC_COL_DIM, 0.5f));
    }
}

/* Level, lives and the sonar battery live in the top bar, next to the title: the maze below is all yours. */
static void draw_panel(const View *v, float t) {
    char buf[32];
    snprintf(buf, sizeof(buf), "LEVEL %d / %d", game.level, EM_LEVELS);
    gfx_text(buf, 206, 7, 20, ARC_COL_CYAN);
    draw_lives();
    draw_pips(v, t);
}

static const char *k_level_hint[EM_LEVELS] = {
    "Learn the sonar. Nobody hunts you here.",
    "A hunter walks these halls. It hears every ping.",
    "Two hunters now. Batteries hide in dead ends.",
    "A bigger maze, and the hunters are quicker.",
    "Three hunters. Ping with care.",
    "The last level: four hunters. Find the exit.",
};

static void draw_banner(const View *v) {
    if (v->banner <= 0.0f || echo_maze_is_over(&game))
        return;
    float a = arc_minf(1.0f, arc_minf(v->banner, BANNER_TIME - v->banner) * 3.0f);
    bool summary = game.level_events > 0;
    bool life = summary && game.last_level_gained_life;
    gfx_band(232, life ? 192 : (summary ? 168 : 134), Fade(BLACK, 0.62f * a));
    char buf[96];
    snprintf(buf, sizeof(buf), "LEVEL %d", game.level);
    gfx_text_center(buf, ARC_SCREEN_W / 2, 240, 54, Fade(ARC_COL_CYAN, a));
    if (game.hunter_count == 0)
        snprintf(buf, sizeof(buf), "%dx%d maze, no hunters", game.mw, game.mh);
    else
        snprintf(buf, sizeof(buf), "%dx%d maze, %d hunter%s", game.mw, game.mh, game.hunter_count,
                 game.hunter_count == 1 ? "" : "s");
    gfx_text_center(buf, ARC_SCREEN_W / 2, 302, 24, Fade(ARC_COL_TEXT, a));
    gfx_text_center(k_level_hint[game.level - 1], ARC_SCREEN_W / 2, 336, 20, Fade(ARC_COL_DIM, a));
    if (summary) {
        snprintf(buf, sizeof(buf), "level %d clear: +%d points in %d s%s", game.level - 1,
                 game.last_level_score, game.last_level_seconds,
                 game.last_level_clean ? "  (no life lost: +300 included)" : "");
        gfx_text_center(buf, ARC_SCREEN_W / 2, 364, 20, Fade(ARC_COL_YELLOW, a));
        if (life)
            gfx_text_center("+1 LIFE", ARC_SCREEN_W / 2, 390, 26, Fade(ARC_COL_GREEN, a));
    }
}

/* The only instruction the game gives: on the very first level, until you have pinged once. */
static void draw_hint(float t) {
    if (game.level != 1 || game.pings > 0 || echo_maze_is_over(&game))
        return;
    int y = arcade_touch_ui() ? 600 : 640;
    const char *msg =
        arcade_touch_ui() ? "tap the round button to send a sonar ping" : "press SPACE to send a sonar ping";
    gfx_band(y - 8, 40, Fade(BLACK, 0.5f));
    gfx_text_center(msg, ARC_SCREEN_W / 2, y, 24, Fade(ARC_COL_TEXT, 0.65f + 0.35f * sinf(t * 3.0f)));
}

static void add_popup(View *v, Vec2 pos, const char *text) {
    for (int i = 0; i < MAX_POPUPS; i++)
        if (v->popups[i].life <= 0.0f) {
            v->popups[i].pos = pos;
            v->popups[i].life = 1.0f;
            snprintf(v->popups[i].text, sizeof(v->popups[i].text), "%s", text);
            return;
        }
}

static void draw_popups(const View *v) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        const Popup *p = &v->popups[i];
        if (p->life <= 0.0f)
            continue;
        int x = (int)(p->pos.x + g_off.x), y = (int)(p->pos.y - (1.0f - p->life) * 36.0f - 34.0f);
        gfx_text_center(p->text, x, y, 32, Fade(ARC_COL_YELLOW, p->life));
        gfx_text_center(p->text, x + 1, y, 32,
                        Fade(ARC_COL_YELLOW, p->life)); /* twice, a pixel apart: bolder */
    }
}

static void draw_end(int frames) {
    float a = arc_minf(1.0f, (float)frames / 30.0f);
    gfx_band(214, 196, Fade(BLACK, 0.72f * a));
    char buf[80];
    if (game.won) {
        gfx_text_center("YOU ESCAPED", ARC_SCREEN_W / 2, 226, 62, Fade(ARC_COL_GREEN, a));
        snprintf(buf, sizeof(buf), "all %d levels   %d lives left", EM_LEVELS, game.lives);
    } else {
        gfx_text_center("LOST IN THE DARK", ARC_SCREEN_W / 2, 226, 62, Fade(ARC_COL_RED, a));
        snprintf(buf, sizeof(buf), "you reached level %d of %d", game.level, EM_LEVELS);
    }
    gfx_text_center(buf, ARC_SCREEN_W / 2, 304, 26, Fade(ARC_COL_TEXT, a));
    snprintf(buf, sizeof(buf), "score %d", echo_maze_score(&game));
    gfx_text_center(buf, ARC_SCREEN_W / 2, 346, 30, Fade(ARC_COL_YELLOW, a));
}

/* ------------------------------------------------------------------------------------------------ */
/* reacting to the logic's event counters                                                           */
/* ------------------------------------------------------------------------------------------------ */
static void push_ripple(View *v, Vec2 pos) {
    for (int i = 0; i < MAX_RIPPLES; i++)
        if (v->ripples[i].age < 0.0f) {
            v->ripples[i].pos = pos;
            v->ripples[i].age = 0.0f;
            return;
        }
}

static void clear_ripples(View *v) {
    for (int i = 0; i < MAX_RIPPLES; i++)
        v->ripples[i].age = -1.0f;
}

/* After hunters were put back (new level, or you were caught) forget what they did before. */
static void resync_hunters(Seen *seen) {
    for (int i = 0; i < EM_MAX_HUNTERS; i++) {
        seen->state[i] = game.hunters[i].state;
        seen->steps[i] = game.hunters[i].steps;
    }
}

static void react(Seen *seen, View *v, ParticleSystem *fx, Shake *shake, const Sounds *snd) {
    if (game.ping_events != seen->pings) {
        seen->pings = game.ping_events;
        play(snd, snd->ping, 0.55f);
    }
    if (game.denied_events != seen->denied) {
        seen->denied = game.denied_events;
        v->deny = 0.5f;
        play(snd, snd->denied, 0.8f);
    }
    if (game.battery_events != seen->batteries) {
        seen->batteries = game.battery_events;
        fx_burst(fx, game.player.x, game.player.y, 16, 170.0f, 0.5f, 2.5f, 255, 214, 64);
        add_popup(v, game.player, "+2");
        play(snd, snd->battery, 0.6f);
    }
    if (game.caught_events != seen->caught) {
        seen->caught = game.caught_events;
        v->red = 1.0f;
        fx_burst(fx, game.last_caught.x, game.last_caught.y, 56, 300.0f, 0.7f, 3.5f, 255, 80, 90);
        shake_start(shake, 14.0f, 0.5f);
        play(snd, snd->caught, 0.9f);
        clear_ripples(v);
        resync_hunters(seen);
    }
    if (game.level_events != seen->levels) {
        seen->levels = game.level_events;
        v->clear = 1.0f;
        v->banner = BANNER_TIME;
        fx_burst(fx, game.player.x, game.player.y, 40, 260.0f, 0.8f, 3.0f, 80, 255, 160);
        shake_start(shake, 6.0f, 0.3f);
        play(snd, game.won ? snd->win : snd->clear, 0.8f);
        clear_ripples(v);
        resync_hunters(seen);
    }
    for (int i = 0; i < game.hunter_count; i++) {
        const echo_maze_Hunter *h = &game.hunters[i];
        if (h->state == EM_CHASE && seen->state[i] != EM_CHASE && h->windup > 0.0f) { /* it noticed you */
            play(snd, snd->alarm, 0.8f);
            shake_start(shake, 5.0f, 0.25f);
        }
        seen->state[i] = h->state;
        if (h->steps != seen->steps[i]) {
            seen->steps[i] = h->steps;
            if (h->audible) { /* you hear it, and see the ripple of its footstep */
                push_ripple(v, h->pos);
                float near_k = 1.0f - (float)arc_maxi(0, h->dist) / (float)(EM_AUDIBLE_TILES + 1);
                play(snd, snd->step, 0.12f + 0.55f * near_k);
            }
        }
    }
}

/* The heartbeat: starts when a hunter is within 12 path tiles and speeds up as it gets closer. */
static void heartbeat(View *v, const Sounds *snd) {
    int d = game.nearest_hunter;
    if (echo_maze_is_over(&game) || d < 0 || d > 12) {
        v->beat = 0.0f;
        v->beat_dub = 0.0f;
        return;
    }
    float closeness = 1.0f - (float)d / 12.0f; /* 0 = far, 1 = on top of you */
    v->beat += ARC_DT;
    if (v->beat >= 1.1f - 0.7f * closeness) {
        v->beat = 0.0f;
        play(snd, snd->beat, 0.25f + 0.6f * closeness);
        v->pulse = 0.45f + 0.55f * closeness;
        v->beat_dub = 0.17f;
    }
    if (v->beat_dub > 0.0f) {
        v->beat_dub -= ARC_DT;
        if (v->beat_dub <= 0.0f)
            play(snd, snd->beat, 0.18f + 0.4f * closeness);
    }
}

static void tick_view(View *v, float dt) {
    v->banner = arc_maxf(0.0f, v->banner - dt);
    v->red = arc_maxf(0.0f, v->red - dt * 1.6f);
    v->deny = arc_maxf(0.0f, v->deny - dt);
    v->pulse = arc_maxf(0.0f, v->pulse - dt * 3.0f);
    v->clear = arc_maxf(0.0f, v->clear - dt * 1.5f);
    for (int i = 0; i < MAX_RIPPLES; i++)
        if (v->ripples[i].age >= 0.0f) {
            v->ripples[i].age += dt;
            if (v->ripples[i].age >= RIPPLE_TIME)
                v->ripples[i].age = -1.0f;
        }
    for (int i = 0; i < MAX_POPUPS; i++)
        v->popups[i].life = arc_maxf(0.0f, v->popups[i].life - dt);
}

/* ------------------------------------------------------------------------------------------------ */
/* the game loop                                                                                    */
/* ------------------------------------------------------------------------------------------------ */
static GameResult play_game(const GameContext *ctx) {
    static ParticleSystem fx;
    static View view;
    Shake shake = {0, 0, 0};
    Rng shake_rng;
    Seen seen;
    Sounds snd;
    memset(&snd, 0, sizeof(snd));
    memset(&seen, 0, sizeof(seen));
    memset(&view, 0, sizeof(view));
    rng_seed(&shake_rng, ctx->seed + 99u);
    echo_maze_init(&game, ctx->seed);
    fx_init(&fx, ctx->seed + 5u);
    clear_ripples(&view);
    view.banner = BANNER_TIME;
    resync_hunters(&seen);
    sounds_load(&snd, !ctx->headless && arcade_audio_ready());

    arcade_loop_begin(ctx);
    float t = 0.0f;
    int end_frames = 0;
    bool end_done = false;
    while (arcade_loop_running()) {
        ArcadeInput in;
        arcade_poll(&in);
        echo_maze_step(&game, &in, ARC_DT);
        react(&seen, &view, &fx, &shake, &snd);
        heartbeat(&view, &snd);
        if (echo_maze_is_over(&game) && !end_done) { /* the end: one big burst */
            end_done = true;
            if (game.won) {
                for (int i = 0; i < 3; i++)
                    fx_burst(&fx, game.player.x, game.player.y, 48, 200.0f + 80.0f * (float)i, 1.0f, 4.0f, 80,
                             255, 160);
            } else {
                fx_burst(&fx, game.last_caught.x, game.last_caught.y, 70, 340.0f, 1.0f, 4.0f, 255, 80, 90);
                shake_start(&shake, 16.0f, 0.5f);
                play(&snd, snd.lose, 0.9f);
            }
        }
        fx_update(&fx, ARC_DT);
        shake_update(&shake, ARC_DT);
        tick_view(&view, ARC_DT);
        t += ARC_DT;
        Vec2 off = shake_offset(&shake, &shake_rng);
        g_off = (Vector2){off.x, off.y};

        char extra[48];
        int secs = (int)game.time;
        snprintf(extra, sizeof(extra), "pings %d   %d:%02d", game.pings, secs / 60, secs % 60);
        arcade_frame_begin();
        gfx_fill_below(0, gfx_rgba(3, 4, 9, 255));
        draw_walls(t);
        draw_items(t);
        draw_exit(t);
        draw_ripples(&view);
        draw_hunters(t);
        draw_ping();
        draw_player(t);
        gfx_draw_particles(&fx, off);
        draw_vignette(&view);
        if (view.red > 0.0f)
            gfx_fill_below(36, Fade(ARC_COL_RED, 0.34f * view.red));
        if (view.clear > 0.0f)
            gfx_fill_below(36, Fade(ARC_COL_GREEN, 0.14f * view.clear));
        g_off = (Vector2){0.0f, 0.0f}; /* the interface does not shake */
        draw_popups(&view);
        draw_banner(&view);
        draw_hint(t);
        gfx_hud("ECHO MAZE", echo_maze_score(&game), extra);
        draw_panel(&view, t); /* after the HUD bar: it shares the bar */
        if (echo_maze_is_over(&game))
            draw_end(end_frames);
        arcade_frame_end();
        if (echo_maze_is_over(&game) && ++end_frames > END_FRAMES)
            break;
    }
    sounds_free(&snd);
    GameResult r;
    r.score = echo_maze_score(&game);
    r.finished = echo_maze_is_over(&game);
    return r;
}

const GameDef game_echo_maze_def = {
    "echo_maze",
    "Echo Maze",
    "Sonar your way out of a black maze, hunters are listening",
    "WASD move / Space: sonar ping (costs a charge, hunters hear it) / find the green exit",
    20,
    play_game};
