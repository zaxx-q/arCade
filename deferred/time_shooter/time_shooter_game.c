/* Time Shooter - raylib front-end. All rules live in time_shooter_logic.c: this file only reads input,
 * calls time_shooter_step() and draws what the state says (plus the juice: particles, popups, sounds). */
#include <stdio.h>
#include <string.h>

#include "arcade/gfx.h"
#include "time_shooter_logic.h"

#define MAX_POPUPS 12
#define DEATH_FRAMES 80 /* the slow-motion tail after dying, in frames */

/* ---- colours: one per enemy kind, so a glance tells you what is coming ---- */
static Color kind_color(int kind) {
    switch (kind) {
    case TS_DASHER:
        return gfx_rgba(255, 160, 40, 255); /* orange */
    case TS_SHOOTER:
        return gfx_rgba(170, 120, 255, 255); /* violet */
    case TS_BRUTE:
        return gfx_rgba(255, 96, 72, 255); /* rust red */
    default:
        return ARC_COL_MAGENTA; /* chaser */
    }
}

static Color pickup_color(int kind) {
    switch (kind) {
    case TS_PICK_SHIELD:
        return ARC_COL_GREEN;
    case TS_PICK_PIERCE:
        return ARC_COL_YELLOW;
    default:
        return ARC_COL_CYAN; /* stasis */
    }
}

static Vector2 v2(Vec2 p, Vec2 shake) {
    Vector2 r = {p.x + shake.x, p.y + shake.y};
    return r;
}

/* ---- front-end only state: things the rules do not care about ---- */
typedef struct Popup {
    Vec2 pos;
    int points, mult;
    float life;
    Color color;
} Popup;

typedef struct Sounds {
    Sound shot, dry, kill, brute, cancel, pickup, stasis, shield, wave, clear, death;
    bool on;
} Sounds;

typedef struct Seen { /* the last value of each event counter the front-end reacted to */
    int kills, hits, cancels, brute_hits, shots, dry, stasis, pickups, waves, clears;
} Seen;

static void sounds_load(Sounds *snd, bool audio) {
    snd->on = audio;
    if (!audio)
        return;
    snd->shot = gfx_make_tone(760.0f, 0.07f, 0.22f);
    snd->dry = gfx_make_tone(190.0f, 0.04f, 0.2f);
    snd->kill = gfx_make_tone(520.0f, 0.12f, 0.3f);
    snd->brute = gfx_make_tone(150.0f, 0.1f, 0.35f);
    snd->cancel = gfx_make_tone(1250.0f, 0.06f, 0.22f);
    snd->pickup = gfx_make_tone(980.0f, 0.18f, 0.35f);
    snd->stasis = gfx_make_tone(170.0f, 0.45f, 0.35f);
    snd->shield = gfx_make_tone(110.0f, 0.4f, 0.5f);
    snd->wave = gfx_make_tone(440.0f, 0.22f, 0.3f);
    snd->clear = gfx_make_tone(660.0f, 0.35f, 0.35f);
    snd->death = gfx_make_tone(70.0f, 0.8f, 0.55f);
}

static void sounds_free(Sounds *snd) {
    if (!snd->on)
        return;
    UnloadSound(snd->shot);
    UnloadSound(snd->dry);
    UnloadSound(snd->kill);
    UnloadSound(snd->brute);
    UnloadSound(snd->cancel);
    UnloadSound(snd->pickup);
    UnloadSound(snd->stasis);
    UnloadSound(snd->shield);
    UnloadSound(snd->wave);
    UnloadSound(snd->clear);
    UnloadSound(snd->death);
}

static void play(const Sounds *snd, Sound s) {
    if (snd->on)
        PlaySound(s);
}

/* ------------------------------------------------------------------------------------------------ */
/* drawing the world                                                                                */
/* ------------------------------------------------------------------------------------------------ */

/* A filled regular polygon built from triangles (counter-clockwise on screen, as DrawTriangle wants). We do
 * not use DrawPoly for the fill because the headless software renderer used in CI does not paint it; the
 * outline (DrawPolyLines) is fine. `rot` is in radians: a vertex points at angle `rot` (0 = right, y grows
 * downwards). */
static void fill_poly(Vector2 c, int sides, float radius, float rot, Color color) {
    float step = ARC_TAU / (float)sides;
    for (int i = 0; i < sides; i++) {
        float a = rot + step * (float)i;
        Vector2 va = {c.x + cosf(a) * radius, c.y + sinf(a) * radius};
        Vector2 vb = {c.x + cosf(a + step) * radius, c.y + sinf(a + step) * radius};
        DrawTriangle(c, vb, va, color);
    }
}

static void draw_dasher_line(const ts_Enemy *e, Vec2 sh, float t) {
    if (e->kind != TS_DASHER || e->phase == TS_PHASE_WALK || e->phase == TS_PHASE_RECOVER)
        return;
    /* the locked line: it brightens as the windup runs out, and stays while the dash is under way */
    float k = e->phase == TS_PHASE_WINDUP ? 1.0f - e->timer / 0.55f : 1.0f;
    float flicker = 0.75f + 0.25f * sinf(t * 40.0f);
    Vec2 end = vec2_add(e->pos, vec2_scale(e->dir, TS_DASH_LENGTH + time_shooter_enemy_radius(e->kind)));
    Color c = kind_color(TS_DASHER);
    DrawLineEx(v2(e->pos, sh), v2(end, sh), 2.0f + 14.0f * k, Fade(c, (0.10f + 0.25f * k) * flicker));
    DrawLineEx(v2(e->pos, sh), v2(end, sh), 2.0f, Fade(c, 0.55f + 0.4f * k));
    DrawCircleLines((int)(end.x + sh.x), (int)(end.y + sh.y), 12.0f,
                    Fade(c, 0.5f + 0.4f * k)); /* where it stops */
}

static void draw_hp_pips(const ts_Enemy *e, Vec2 sh, float r) {
    int max_hp = time_shooter_enemy_hp(e->kind);
    for (int i = 0; i < max_hp; i++) {
        float x = e->pos.x + sh.x + ((float)i - (float)(max_hp - 1) / 2.0f) * 11.0f;
        float y = e->pos.y + sh.y - r - 10.0f;
        DrawCircleV((Vector2){x, y}, 3.5f, i < e->hp ? ARC_COL_TEXT : Fade(ARC_COL_DIM, 0.5f));
    }
}

static void draw_enemy(const ts_Enemy *e, const time_shooter_State *s, Vec2 sh, float t, Vec2 trail) {
    float r = time_shooter_enemy_radius(e->kind);
    Color c = kind_color(e->kind);
    Vector2 p = v2(e->pos, sh);
    if (e->hurt > 0.0f) /* a hit flash: white for a moment */
        c = ColorLerp(c, ARC_COL_TEXT, arc_minf(1.0f, e->hurt / 0.15f));
    /* motion trail: it exists only while the enemy really moves, so a frozen world has none */
    if (vec2_len(trail) > 0.5f)
        DrawLineEx(p, (Vector2){p.x - trail.x * 5.0f, p.y - trail.y * 5.0f}, r * 1.2f, Fade(c, 0.22f));
    switch (e->kind) {
    case TS_DASHER: {
        /* a diamond whose tip points the way it will dash (or at the player while it walks) */
        Vec2 look = e->dir;
        if (e->phase == TS_PHASE_WALK || e->phase == TS_PHASE_RECOVER)
            look = vec2_norm(vec2_sub(s->player, e->pos));
        float rot = atan2f(look.y, look.x);
        DrawCircleV(p, r * 1.7f, Fade(c, 0.10f));
        fill_poly(p, 4, r * 1.45f, rot, c);
        DrawPolyLines(p, 4, r * 1.45f, rot * 180.0f / ARC_PI, ARC_COL_TEXT);
        break;
    }
    case TS_SHOOTER: {
        float aim = atan2f(s->player.x - e->pos.x, s->player.y - e->pos.y);
        DrawCircleV(p, r * 1.9f, Fade(c, 0.10f));
        fill_poly(p, 6, r * 1.2f, t * 0.35f, c);
        DrawPolyLines(p, 6, r * 1.2f, t * 0.35f * 180.0f / ARC_PI, ARC_COL_TEXT);
        /* the gun barrel points at the player; it glows when a shot is about to leave */
        Vector2 muzzle = {p.x + sinf(aim) * (r + 9.0f), p.y + cosf(aim) * (r + 9.0f)};
        float soon = e->timer < 0.5f ? 1.0f - e->timer / 0.5f : 0.0f;
        DrawLineEx(p, muzzle, 5.0f, ColorLerp(ARC_COL_TEXT, ARC_COL_RED, soon));
        if (soon > 0.0f)
            DrawCircleV(muzzle, 3.0f + 5.0f * soon, Fade(ARC_COL_RED, 0.4f + 0.5f * soon));
        break;
    }
    case TS_BRUTE:
        DrawCircleV(p, r * 1.7f, Fade(c, 0.10f));
        DrawRectanglePro((Rectangle){p.x, p.y, r * 2.0f, r * 2.0f}, (Vector2){r, r}, t * 12.0f, c);
        DrawRectanglePro((Rectangle){p.x, p.y, r * 1.1f, r * 1.1f}, (Vector2){r * 0.55f, r * 0.55f},
                         t * 12.0f, Fade(ARC_COL_BG, 0.7f));
        draw_hp_pips(e, sh, r);
        break;
    default: /* chaser */
        gfx_glow_circle(p.x, p.y, r, c);
        break;
    }
}

static void draw_bullet(const ts_Bullet *b, const time_shooter_State *s, Vec2 sh, float t) {
    Vector2 p = v2(b->pos, sh);
    Vec2 dir = vec2_norm(b->vel);
    /* the tail stretches with time: long while the world runs, a short stub while it hangs frozen */
    float tail = 8.0f + 16.0f * s->time_scale;
    Vector2 back = {p.x - dir.x * tail, p.y - dir.y * tail};
    if (b->from_enemy) {
        DrawCircleV(p, 13.0f + 2.0f * sinf(t * 12.0f),
                    Fade(ARC_COL_RED, 0.14f)); /* a hanging bullet pulses */
        DrawLineEx(p, back, 5.0f, Fade(ARC_COL_RED, 0.5f));
        DrawCircleV(p, 6.0f, ARC_COL_RED);
        DrawCircleV(p, 2.8f, ARC_COL_TEXT);
        return;
    }
    Color c = b->pierce ? gfx_rgba(170, 255, 255, 255) : ARC_COL_YELLOW;
    if (b->pierce)
        tail *= 1.8f;
    gfx_glow_line(vec2(p.x - dir.x * tail, p.y - dir.y * tail), vec2(p.x, p.y), b->pierce ? 5.0f : 4.0f, c);
    DrawCircleV(p, 3.0f, ARC_COL_TEXT);
}

static void draw_pickup(const ts_Pickup *p, Vec2 sh, float t) {
    Color c = pickup_color(p->kind);
    float bob = sinf(t * 3.0f + p->pos.x) * 4.0f;
    Vector2 q = v2(p->pos, sh);
    q.y += bob;
    float fade =
        p->life < 3.0f ? (sinf(t * 18.0f) > 0.0f ? 1.0f : 0.35f) : 1.0f; /* blinks when about to vanish */
    gfx_glow_circle(q.x, q.y, 11.0f, Fade(c, 0.25f * fade));
    DrawRing(q, 15.0f, 17.0f, -90.0f, -90.0f + 360.0f * p->life / TS_PICKUP_LIFE, 40, Fade(c, fade));
    switch (p->kind) {
    case TS_PICK_SHIELD:
        DrawPolyLines(q, 6, 9.0f, 0.0f, Fade(c, fade));
        fill_poly(q, 6, 4.0f, 0.0f, Fade(c, fade));
        break;
    case TS_PICK_PIERCE:
        DrawLineEx((Vector2){q.x - 9.0f, q.y}, (Vector2){q.x + 9.0f, q.y}, 3.0f, Fade(c, fade));
        DrawTriangle((Vector2){q.x + 12.0f, q.y}, (Vector2){q.x + 4.0f, q.y - 6.0f},
                     (Vector2){q.x + 4.0f, q.y + 6.0f}, Fade(c, fade));
        break;
    default: /* stasis: a little clock */
        DrawCircleLines((int)q.x, (int)q.y, 9.0f, Fade(c, fade));
        DrawLineEx(q, (Vector2){q.x, q.y - 6.0f}, 2.0f, Fade(c, fade));
        DrawLineEx(q, (Vector2){q.x + 4.0f, q.y}, 2.0f, Fade(c, fade));
        break;
    }
}

static void draw_player(const time_shooter_State *s, Vec2 sh, float t) {
    Vector2 p = v2(s->player, sh);
    bool blink = s->invuln > 0.0f && sinf(t * 45.0f) > 0.0f;
    if (!blink)
        gfx_glow_circle(p.x, p.y, TS_PLAYER_R, ARC_COL_CYAN);
    if (s->shield) { /* a rotating hexagon of green */
        DrawPolyLines(p, 6, 27.0f, t * 60.0f, ARC_COL_GREEN);
        DrawPolyLines(p, 6, 29.0f, t * 60.0f, Fade(ARC_COL_GREEN, 0.4f));
    }
    if (s->stasis_left > 0.0f) { /* the clock ring around the player: the sweep is the time you have left */
        float f = s->stasis_left / TS_STASIS_TIME;
        DrawRing(p, 34.0f, 38.0f, -90.0f, -90.0f + 360.0f * f, 60, ARC_COL_CYAN);
        DrawCircleLines((int)p.x, (int)p.y, 34.0f, Fade(ARC_COL_CYAN, 0.4f));
        float a = -ARC_PI / 2.0f + ARC_TAU * f;
        DrawLineEx(p, (Vector2){p.x + cosf(a) * 30.0f, p.y + sinf(a) * 30.0f}, 2.0f,
                   Fade(ARC_COL_CYAN, 0.8f));
    }
}

/* A thin sight line from the player to the pointer while the world is frozen: aiming costs nothing. */
static void draw_laser(const time_shooter_State *s, const ArcadeInput *in, Vec2 sh) {
    if (s->time_scale > 0.5f || s->wave_state != TS_WAVE_FIGHT)
        return;
    Vec2 aim = vec2(in->aim_x, in->aim_y);
    Vec2 dir = vec2_norm(vec2_sub(aim, s->player));
    if (dir.x == 0.0f && dir.y == 0.0f)
        return;
    float len = vec2_dist(aim, s->player);
    for (float d = 22.0f; d < len; d += 18.0f) { /* a dotted line */
        Vec2 q = vec2_add(s->player, vec2_scale(dir, d));
        DrawCircleV(v2(q, sh), 1.6f, Fade(s->stasis_left > 0.0f ? ARC_COL_CYAN : ARC_COL_TEXT, 0.55f));
    }
    DrawCircleLines((int)(aim.x + sh.x), (int)(aim.y + sh.y), 9.0f, Fade(ARC_COL_YELLOW, 0.8f));
    DrawCircleLines((int)(aim.x + sh.x), (int)(aim.y + sh.y), 2.0f, Fade(ARC_COL_YELLOW, 0.8f));
}

static void draw_world(const time_shooter_State *s, const ArcadeInput *in, const Vec2 *trails, Vec2 sh,
                       float t) {
    for (int i = 0; i < TS_MAX_PICKUPS; i++)
        if (s->pickups[i].alive)
            draw_pickup(&s->pickups[i], sh, t);
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        if (s->enemies[i].alive)
            draw_dasher_line(&s->enemies[i], sh, t);
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        if (s->enemies[i].alive)
            draw_enemy(&s->enemies[i], s, sh, t, trails[i]);
    for (int i = 0; i < TS_MAX_BULLETS; i++)
        if (s->bullets[i].alive)
            draw_bullet(&s->bullets[i], s, sh, t);
    draw_laser(s, in, sh);
    draw_player(s, sh, t);
}

/* ------------------------------------------------------------------------------------------------ */
/* HUD                                                                                              */
/* ------------------------------------------------------------------------------------------------ */

/* The TIME gauge shows time_scale itself: it fills fast when you move and drains slowly when you stop. */
static void draw_time_gauge(const time_shooter_State *s) {
    int x = 16, y = 50, w = 200;
    DrawRectangle(x - 2, y - 2, w + 4, 14, Fade(ARC_COL_PANEL, 0.9f));
    Color c = s->stasis_left > 0.0f ? ARC_COL_CYAN : ColorLerp(ARC_COL_CYAN, ARC_COL_GREEN, s->time_scale);
    DrawRectangle(x, y, (int)((float)w * s->time_scale), 10, c);
    for (int i = 1; i < 4; i++)
        DrawLine(x + w * i / 4, y, x + w * i / 4, y + 10, Fade(ARC_COL_BG, 0.8f));
    gfx_text(s->stasis_left > 0.0f ? "STASIS" : "TIME", x + w + 10, y - 5, 16,
             s->stasis_left > 0.0f ? ARC_COL_CYAN : ARC_COL_DIM);
}

static void draw_resources(const time_shooter_State *s) {
    /* ammo: a pip per round, the next one fills up while the world runs */
    for (int i = 0; i < TS_AMMO_MAX; i++) {
        Rectangle r = {16.0f + (float)i * 18.0f, 70.0f, 13.0f, 20.0f};
        DrawRectangleLinesEx(r, 1.0f, Fade(ARC_COL_YELLOW, 0.5f));
        if (i < s->ammo)
            DrawRectangle((int)r.x + 2, (int)r.y + 2, 9, 16, ARC_COL_YELLOW);
        else if (i == s->ammo) {
            int h = (int)(16.0f * s->ammo_timer / 0.5f);
            DrawRectangle((int)r.x + 2, (int)r.y + 18 - h, 9, h, Fade(ARC_COL_YELLOW, 0.45f));
        }
    }
    gfx_text("AMMO", 16 + TS_AMMO_MAX * 18 + 6, 70, 16, ARC_COL_DIM);
    /* stasis charges: little clocks */
    for (int i = 0; i < TS_STASIS_MAX; i++) {
        Vector2 c = {24.0f + (float)i * 24.0f, 108.0f};
        if (i < s->stasis_charges) {
            DrawCircleV(c, 9.0f, Fade(ARC_COL_CYAN, 0.25f));
            DrawCircleLines((int)c.x, (int)c.y, 9.0f, ARC_COL_CYAN);
            DrawLineEx(c, (Vector2){c.x, c.y - 6.0f}, 2.0f, ARC_COL_CYAN);
            DrawLineEx(c, (Vector2){c.x + 4.0f, c.y}, 2.0f, ARC_COL_CYAN);
        } else {
            DrawCircleLines((int)c.x, (int)c.y, 9.0f, Fade(ARC_COL_DIM, 0.5f));
        }
    }
    gfx_text(arcade_touch_ui() ? "STASIS [button]" : "STASIS [space]", 16 + TS_STASIS_MAX * 24 + 6, 98, 16,
             ARC_COL_DIM);
    int row = 126;
    if (s->shield) {
        DrawPolyLines((Vector2){24.0f, (float)row + 8.0f}, 6, 10.0f, 0.0f, ARC_COL_GREEN);
        gfx_text("SHIELD", 42, row - 2, 16, ARC_COL_GREEN);
        row += 24;
    }
    if (s->pierce_shots > 0) {
        char buf[32];
        snprintf(buf, sizeof(buf), "PIERCE x%d", s->pierce_shots);
        DrawTriangle((Vector2){32.0f, (float)row + 8.0f}, (Vector2){22.0f, (float)row + 1.0f},
                     (Vector2){22.0f, (float)row + 15.0f}, ARC_COL_YELLOW);
        gfx_text(buf, 42, row - 2, 16, ARC_COL_YELLOW);
    }
}

static void draw_combo(const time_shooter_State *s) {
    if (s->chain <= 0)
        return;
    char buf[48];
    int mult = time_shooter_multiplier(s);
    snprintf(buf, sizeof(buf), "x%d", mult);
    Color c = mult >= TS_COMBO_MAX_MULT ? ARC_COL_MAGENTA : (mult >= 3 ? ARC_COL_YELLOW : ARC_COL_TEXT);
    gfx_text_right(buf, ARC_SCREEN_W - 16, 48, 40, c);
    snprintf(buf, sizeof(buf), "%d in a row", s->chain);
    gfx_text_right(buf, ARC_SCREEN_W - 16, 92, 16, ARC_COL_DIM);
    int w = 150, x = ARC_SCREEN_W - 16 - w;
    DrawRectangle(x, 114, w, 6, Fade(ARC_COL_PANEL, 0.9f));
    DrawRectangle(x, 114, (int)((float)w * s->combo_timer / TS_COMBO_WINDOW), 6, c); /* runs in WORLD time */
}

static const char *new_enemy_text(int wave) {
    switch (wave) {
    case 2:
        return "NEW: DASHER  -  its line shows where it will dash";
    case 3:
        return "NEW: SHOOTER  -  shoot its bullets out of the air";
    case 4:
        return "NEW: BRUTE  -  it takes three hits";
    default:
        return "";
    }
}

static void draw_banners(const time_shooter_State *s, float clear_timer, int clear_bonus) {
    char buf[64];
    if (s->wave_state == TS_WAVE_BANNER) {
        float a = arc_minf(1.0f, arc_minf(s->wave_timer / 0.3f, (TS_BANNER_TIME - s->wave_timer) / 0.15f));
        snprintf(buf, sizeof(buf), "WAVE %d", s->wave);
        gfx_text_center(buf, ARC_SCREEN_W / 2, 170, 64, Fade(ARC_COL_CYAN, a));
        gfx_text_center(new_enemy_text(s->wave), ARC_SCREEN_W / 2, 255, 22, Fade(ARC_COL_TEXT, a));
    } else if (clear_timer > 0.0f) {
        float a = arc_minf(1.0f, clear_timer / 0.5f);
        gfx_text_center("WAVE CLEARED", ARC_SCREEN_W / 2, 170, 56, Fade(ARC_COL_GREEN, a));
        snprintf(buf, sizeof(buf), "+%d", clear_bonus);
        gfx_text_center(buf, ARC_SCREEN_W / 2, 240, 36, Fade(ARC_COL_YELLOW, a));
        if (s->wave_state == TS_WAVE_INTERMISSION)
            gfx_text_center("grab the pickup", ARC_SCREEN_W / 2, 290, 20, Fade(ARC_COL_DIM, a));
    }
}

static void draw_hint(const time_shooter_State *s) {
    if (s->wave != 1 || s->kills >= 4 || s->wave_state == TS_WAVE_BANNER)
        return;
    if (arcade_touch_ui())
        gfx_text_center("stick: move (time runs)   2nd finger: aim + shoot   button: STASIS",
                        ARC_SCREEN_W / 2, 650, 20, ARC_COL_DIM);
    else
        gfx_text_center("WASD: move (time runs)   mouse: aim + shoot   Space: STASIS   stand still = frozen",
                        ARC_SCREEN_W / 2, 680, 20, ARC_COL_DIM);
}

static void draw_popups(const Popup *popups, Vec2 sh) {
    char buf[24];
    for (int i = 0; i < MAX_POPUPS; i++) {
        const Popup *p = &popups[i];
        if (p->life <= 0.0f)
            continue;
        float k = p->life / 0.9f;
        snprintf(buf, sizeof(buf), p->mult > 1 ? "+%d x%d" : "+%d", p->points, p->mult);
        gfx_text_center(buf, (int)(p->pos.x + sh.x), (int)(p->pos.y + sh.y - (1.0f - k) * 38.0f - 14.0f), 20,
                        Fade(p->color, arc_minf(1.0f, k * 1.6f)));
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* the loop                                                                                         */
/* ------------------------------------------------------------------------------------------------ */

static void add_popup(Popup *popups, Vec2 pos, int points, int mult, Color c) {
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

static void kill_burst(ParticleSystem *fx, Vec2 at, int kind) {
    Color c = kind_color(kind);
    int n = kind == TS_BRUTE ? 56 : 24;
    float speed = kind == TS_BRUTE ? 340.0f : 260.0f;
    fx_burst(fx, at.x, at.y, n, speed, 0.6f, kind == TS_BRUTE ? 4.5f : 3.0f, c.r, c.g, c.b);
}

/* Reacts to the logic's event counters: particles, shake, popups and sounds. Nothing here changes a rule. */
static void react(const time_shooter_State *s, Seen *seen, ParticleSystem *fx, Shake *shake, Popup *popups,
                  const Sounds *snd, float *clear_timer) {
    if (s->shot_events != seen->shots) {
        seen->shots = s->shot_events;
        play(snd, snd->shot);
    }
    if (s->dry_events != seen->dry) {
        seen->dry = s->dry_events;
        play(snd, snd->dry);
    }
    if (s->kills != seen->kills) {
        seen->kills = s->kills;
        kill_burst(fx, s->last_kill, s->last_kill_kind);
        shake_start(shake, s->last_kill_kind == TS_BRUTE ? 10.0f : 5.0f, 0.15f);
        int shown_mult = s->last_kill_points / (s->last_kill_kind == TS_BRUTE ? 250 : 100);
        add_popup(popups, s->last_kill, s->last_kill_points, shown_mult,
                  shown_mult >= 3 ? ARC_COL_YELLOW : ARC_COL_TEXT);
        play(snd, s->last_kill_kind == TS_BRUTE ? snd->brute : snd->kill);
    }
    if (s->brute_hit_events != seen->brute_hits) {
        seen->brute_hits = s->brute_hit_events;
        fx_burst(fx, s->last_brute_hit.x, s->last_brute_hit.y, 10, 200.0f, 0.4f, 3.0f, 255, 140, 120);
        play(snd, snd->brute);
    }
    if (s->cancel_events != seen->cancels) {
        seen->cancels = s->cancel_events;
        fx_burst(fx, s->last_cancel.x, s->last_cancel.y, 12, 220.0f, 0.35f, 2.5f, 255, 214, 64);
        play(snd, snd->cancel);
    }
    if (s->hit_events != seen->hits) {
        seen->hits = s->hit_events;
        fx_burst(fx, s->last_hit.x, s->last_hit.y, 60, 480.0f, 0.7f, 4.0f, 80, 255, 160);
        shake_start(shake, 14.0f, 0.3f);
        play(snd, snd->shield);
    }
    if (s->pickup_events != seen->pickups) {
        seen->pickups = s->pickup_events;
        Color c = pickup_color(s->last_pickup_kind);
        fx_burst(fx, s->player.x, s->player.y, 22, 220.0f, 0.5f, 3.0f, c.r, c.g, c.b);
        play(snd, snd->pickup);
    }
    if (s->stasis_events != seen->stasis) {
        seen->stasis = s->stasis_events;
        fx_burst(fx, s->player.x, s->player.y, 30, 300.0f, 0.5f, 3.0f, 0, 229, 255);
        play(snd, snd->stasis);
    }
    if (s->wave_events != seen->waves) {
        seen->waves = s->wave_events;
        play(snd, snd->wave);
    }
    if (s->clear_events != seen->clears) {
        seen->clears = s->clear_events;
        *clear_timer = 2.4f;
        for (int i = 0; i < 6; i++)
            fx_burst(fx, 160.0f + 192.0f * (float)i, 200.0f, 16, 200.0f, 0.8f, 3.0f, 80, 255, 160);
        play(snd, snd->clear);
    }
}

static GameResult play_game(const GameContext *ctx) {
    static time_shooter_State s;
    static ParticleSystem fx;
    static Popup popups[MAX_POPUPS];
    static Vec2 prev[TS_MAX_ENEMIES], trails[TS_MAX_ENEMIES];
    Shake shake = {0, 0, 0};
    Rng shake_rng;
    Seen seen = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    Sounds snd;
    memset(&snd, 0, sizeof(snd));
    rng_seed(&shake_rng, ctx->seed + 99u);
    time_shooter_init(&s, ctx->seed);
    fx_init(&fx, ctx->seed + 1u);
    for (int i = 0; i < MAX_POPUPS; i++)
        popups[i].life = 0.0f;
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        prev[i] = vec2(0, 0);
        trails[i] = vec2(0, 0);
    }
    sounds_load(&snd, !ctx->headless && arcade_audio_ready());

    arcade_loop_begin(ctx);
    float world_clock = 0.0f; /* the backdrop grid runs on world time: it freezes with the world */
    float t = 0.0f, clear_timer = 0.0f;
    int dead_frames = 0;
    bool death_done = false;
    while (arcade_loop_running()) {
        ArcadeInput in;
        arcade_poll(&in);
        time_shooter_step(&s, &in, ARC_DT);
        if (s.over && !death_done) { /* the end: a big burst, a heavy shake and a slow-motion tail */
            death_done = true;
            fx_burst(&fx, s.player.x, s.player.y, 70, 420.0f, 1.0f, 4.5f, 0, 229, 255);
            shake_start(&shake, 18.0f, 0.5f);
            play(&snd, snd.death);
        }
        react(&s, &seen, &fx, &shake, popups, &snd, &clear_timer);

        float fdt = s.over ? ARC_DT * 0.25f : ARC_DT; /* slow motion after death */
        fx_update(&fx, fdt);
        shake_update(&shake, fdt);
        t += fdt;
        world_clock += ARC_DT * s.time_scale;
        clear_timer = arc_maxf(0.0f, clear_timer - ARC_DT);
        for (int i = 0; i < MAX_POPUPS; i++)
            popups[i].life = arc_maxf(0.0f, popups[i].life - fdt);
        for (int i = 0; i < TS_MAX_ENEMIES; i++) { /* how far each enemy moved this frame (for its trail) */
            Vec2 d = s.enemies[i].alive ? vec2_sub(s.enemies[i].pos, prev[i]) : vec2(0, 0);
            trails[i] = vec2_len(d) > 30.0f ? vec2(0, 0) : d; /* a fresh spawn is not a speed streak */
            prev[i] = s.enemies[i].pos;
        }

        Vec2 off = shake_offset(&shake, &shake_rng);
        char extra[48];
        snprintf(extra, sizeof(extra), "WAVE %d   %d left", s.wave, time_shooter_enemies_left(&s));
        arcade_frame_begin();
        gfx_backdrop(world_clock);
        if (s.stasis_left > 0.0f) { /* stasis look: a cool tint and a frame of light */
            gfx_fill_below(36, Fade(ARC_COL_CYAN, 0.07f));
            Rectangle b = arcade_view_bounds();
            DrawRectangleLinesEx((Rectangle){b.x, 36.0f, b.width, b.height - 36.0f}, 6.0f,
                                 Fade(ARC_COL_CYAN, 0.35f));
        } else if (s.time_scale < 0.5f) {
            gfx_fill_below(36, Fade(ARC_COL_CYAN, 0.03f));
        }
        draw_world(&s, &in, trails, off, t);
        gfx_draw_particles(&fx, off);
        draw_popups(popups, off);
        draw_time_gauge(&s);
        draw_resources(&s);
        draw_combo(&s);
        draw_banners(&s, clear_timer, s.last_clear_bonus);
        draw_hint(&s);
        gfx_hud("TIME SHOOTER", time_shooter_score(&s), extra);
        if (s.over)
            gfx_text_center("GAME OVER", ARC_SCREEN_W / 2, 300, 56,
                            Fade(ARC_COL_RED, arc_minf(1.0f, (float)dead_frames / 20.0f)));
        arcade_frame_end();
        if (s.over && ++dead_frames > DEATH_FRAMES)
            break;
    }
    sounds_free(&snd);
    GameResult r;
    r.score = time_shooter_score(&s);
    r.finished = time_shooter_is_over(&s);
    return r;
}

const GameDef game_time_shooter_def = {
    "time_shooter",
    "Time Shooter",
    "Time only moves when you move",
    "WASD move (time runs) / mouse aim + click shoot / Space stasis / stand still = frozen",
    10,
    play_game};
