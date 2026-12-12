#include "time_shooter_logic.h"

/* ---- tunable numbers (GAME.md lists them all) ---- */
#define PLAYER_SPEED 260.0f
#define BULLET_SPEED 720.0f
#define ENEMY_BULLET_SPEED 240.0f
#define FIRE_COOLDOWN 0.25f
#define FIRE_BURST 0.20f /* firing lets time run for a moment so shots can land */
#define AMMO_REGEN 0.5f  /* WORLD seconds per ammo: standing still does not refill it */
#define TAU_UP 0.05f     /* time constant when the world speeds up (fast: moving feels instant) */
#define TAU_DOWN 0.12f   /* ... and when it slows down (slower: the gauge shows the fade) */
#define SNAP_DIST 0.002f /* closer than this to the target = exactly the target */
#define KILL_DROP_CHANCE 0.06f
#define CANCEL_POINTS 10
#define SPAWN_MIN_DIST 280.0f
#define PICKUP_MIN_DIST 200.0f
#define START_STASIS 1

#define CHASER_MIN_SPEED 70.0f
#define CHASER_MAX_SPEED 110.0f
#define DASHER_WALK_SPEED 50.0f
#define DASHER_TRIGGER 300.0f /* it starts a windup when the player is this close */
#define DASHER_WINDUP 0.55f
#define DASHER_DASH 0.40f
#define DASHER_DASH_SPEED 560.0f
#define DASHER_RECOVER 0.70f
#define SHOOTER_SPEED 90.0f
#define SHOOTER_NEAR 270.0f /* backs off when the player is closer than this ... */
#define SHOOTER_FAR 330.0f  /* ... and approaches when farther than this */
#define BRUTE_SPEED 55.0f
#define BRUTE_POINTS 250
#define NORMAL_POINTS 100
#define ENEMY_BULLET_R 6.0f
/* the spawn clock never runs slower than this share of REAL time (anti-camping, see update_spawns) */
#define SPAWN_REAL_RATE 0.25f
#define SEPARATION_RATE 10.0f /* how fast overlapping enemies slide apart (per world second) */
#define WAVE_BONUS 250        /* x wave number */

/* The hand-written part of the wave table (wave 1 = row 0). Columns: chaser, dasher, shooter, brute; gap. */
static const ts_Wave WAVES[TS_WAVE_ROWS] = {
    {{7, 0, 0, 0}, 1.00f}, /* 1: only chasers, learn the hook */
    {{6, 3, 0, 0}, 0.95f}, /* 2: dashers */
    {{5, 2, 2, 0}, 0.95f}, /* 3: shooters */
    {{5, 2, 1, 1}, 0.90f}, /* 4: the first brute */
    {{6, 3, 2, 1}, 0.85f}, /* 5 */
    {{6, 4, 3, 2}, 0.80f}, /* 6: everything; later waves repeat this row, bigger */
};

/* ------------------------------------------------------------------------------------------------ */
/* small pure helpers                                                                               */
/* ------------------------------------------------------------------------------------------------ */

float time_shooter_ease_scale(float current, float target, float dt) {
    float tau = target > current ? TAU_UP : TAU_DOWN;
    float next = current + (target - current) * (1.0f - expf(-dt / tau));
    if (fabsf(next - target) < SNAP_DIST)
        next = target; /* land exactly on the limit: the gauge reads 100% and the idle floor precisely */
    return next;
}

float time_shooter_enemy_radius(int kind) {
    switch (kind) {
    case TS_DASHER:
        return 11.0f;
    case TS_BRUTE:
        return 22.0f;
    default:
        return 12.0f; /* chaser and shooter */
    }
}

int time_shooter_enemy_hp(int kind) {
    return kind == TS_BRUTE ? 3 : 1;
}

ts_Wave time_shooter_wave_def(int wave) {
    int row = arc_clampi(wave, 1, TS_WAVE_ROWS) - 1;
    ts_Wave w = WAVES[row];
    int extra = wave - TS_WAVE_ROWS;
    if (extra > 0) { /* past the table: the last row again, 18% more units per extra wave, spawning faster */
        float more = 1.0f + 0.18f * (float)extra;
        for (int k = 0; k < TS_KIND_COUNT; k++)
            w.counts[k] = (int)((float)w.counts[k] * more + 0.5f);
        w.gap = arc_maxf(0.45f, w.gap - 0.02f * (float)extra);
    }
    return w;
}

float time_shooter_wave_speed(int wave) {
    return 1.0f + 0.04f * (float)arc_maxi(0, wave - 1);
}

float time_shooter_shot_interval(int wave) {
    return arc_maxf(1.1f, 2.0f - 0.1f * (float)arc_maxi(0, wave - 1));
}

int time_shooter_multiplier(const time_shooter_State *s) {
    return arc_mini(TS_COMBO_MAX_MULT, 1 + s->chain / 3);
}

int time_shooter_enemies_left(const time_shooter_State *s) {
    int n = 0;
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        n += s->enemies[i].alive ? 1 : 0;
    for (int k = 0; k < TS_KIND_COUNT; k++)
        n += s->queue[k];
    return n;
}

/* ------------------------------------------------------------------------------------------------ */
/* setup                                                                                            */
/* ------------------------------------------------------------------------------------------------ */

static void start_wave_banner(time_shooter_State *s, int wave) {
    s->wave = wave;
    s->wave_state = TS_WAVE_BANNER;
    s->wave_timer = TS_BANNER_TIME;
    s->wave_events++;
}

void time_shooter_init(time_shooter_State *s, unsigned seed) {
    rng_seed(&s->rng, seed);
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        s->enemies[i].alive = false;
    for (int i = 0; i < TS_MAX_BULLETS; i++)
        s->bullets[i].alive = false;
    for (int i = 0; i < TS_MAX_PICKUPS; i++)
        s->pickups[i].alive = false;
    s->player = vec2(ARC_SCREEN_W / 2.0f, ARC_SCREEN_H / 2.0f);
    s->time_scale = TS_IDLE_SCALE;
    s->spawn_timer = 0.0f;
    s->cooldown = 0.0f;
    s->burst = 0.0f;
    s->world_time = 0.0f;
    s->ammo = TS_AMMO_MAX;
    s->ammo_timer = 0.0f;
    s->stasis_charges = START_STASIS;
    s->stasis_left = 0.0f;
    s->shield = false;
    s->invuln = 0.0f;
    s->pierce_shots = 0;
    for (int k = 0; k < TS_KIND_COUNT; k++)
        s->queue[k] = 0;
    s->pickup_rot = 0;
    s->points = 0;
    s->chain = 0;
    s->combo_timer = 0.0f;
    s->kills = 0;
    s->last_kill = s->player;
    s->last_kill_kind = TS_CHASER;
    s->last_kill_points = 0;
    s->last_hit = s->player;
    s->hit_events = 0;
    s->last_cancel = s->player;
    s->cancel_events = 0;
    s->last_brute_hit = s->player;
    s->brute_hit_events = 0;
    s->shot_events = 0;
    s->dry_events = 0;
    s->stasis_events = 0;
    s->pickup_events = 0;
    s->last_pickup_kind = TS_PICK_STASIS;
    s->wave_events = 0;
    s->clear_events = 0;
    s->last_clear_bonus = 0;
    s->over = false;
    start_wave_banner(s, 1); /* wave_events becomes 1: the front-end shows the first banner */
}

/* ------------------------------------------------------------------------------------------------ */
/* pools: bullets, pickups, enemies                                                                 */
/* ------------------------------------------------------------------------------------------------ */

/* A full array means "skip it" (never an error). Returns the slot or NULL. */
static ts_Bullet *add_bullet(time_shooter_State *s, Vec2 pos, Vec2 vel, bool from_enemy) {
    for (int i = 0; i < TS_MAX_BULLETS; i++) {
        ts_Bullet *b = &s->bullets[i];
        if (b->alive)
            continue;
        b->pos = pos;
        b->vel = vel;
        b->hits_left = 1;
        b->last_hit = -1;
        b->from_enemy = from_enemy;
        b->pierce = false;
        b->alive = true;
        return b;
    }
    return NULL;
}

static void spawn_pickup(time_shooter_State *s, int kind, Vec2 pos) {
    for (int i = 0; i < TS_MAX_PICKUPS; i++) {
        ts_Pickup *p = &s->pickups[i];
        if (p->alive)
            continue;
        p->pos = vec2(arc_clampf(pos.x, 40.0f, ARC_SCREEN_W - 40.0f),
                      arc_clampf(pos.y, TS_TOP_MARGIN + 40.0f, ARC_SCREEN_H - 40.0f));
        p->kind = kind;
        p->life = TS_PICKUP_LIFE;
        p->alive = true;
        return;
    }
}

/* A random spot on the edge of the arena, at least SPAWN_MIN_DIST from the player (6 tries, then take it). */
static Vec2 edge_spawn_point(time_shooter_State *s) {
    Vec2 p = vec2(0, 0);
    for (int attempt = 0; attempt < 6; attempt++) {
        int side = rng_range(&s->rng, 0, 3);
        float along_x = rng_rangef(&s->rng, 0.0f, (float)ARC_SCREEN_W);
        float along_y = rng_rangef(&s->rng, TS_TOP_MARGIN, (float)ARC_SCREEN_H);
        p = side == 0   ? vec2(along_x, TS_TOP_MARGIN)
            : side == 1 ? vec2(along_x, (float)ARC_SCREEN_H)
            : side == 2 ? vec2(0.0f, along_y)
                        : vec2((float)ARC_SCREEN_W, along_y);
        if (vec2_dist(p, s->player) > SPAWN_MIN_DIST)
            break;
    }
    return p;
}

static void spawn_enemy(time_shooter_State *s, int kind) {
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        ts_Enemy *e = &s->enemies[i];
        if (e->alive)
            continue;
        float scale = time_shooter_wave_speed(s->wave);
        e->pos = edge_spawn_point(s);
        e->dir = vec2(1.0f, 0.0f);
        e->kind = kind;
        e->phase = TS_PHASE_WALK;
        e->hp = time_shooter_enemy_hp(kind);
        e->hurt = 0.0f;
        e->timer = 0.0f;
        switch (kind) {
        case TS_DASHER:
            e->speed = DASHER_WALK_SPEED * scale;
            break;
        case TS_SHOOTER:
            e->speed = SHOOTER_SPEED;
            e->timer = rng_rangef(&s->rng, 0.6f, time_shooter_shot_interval(s->wave)); /* not in sync */
            break;
        case TS_BRUTE:
            e->speed = BRUTE_SPEED * scale;
            break;
        default:
            e->speed = rng_rangef(&s->rng, CHASER_MIN_SPEED, CHASER_MAX_SPEED) * scale;
            break;
        }
        e->alive = true;
        return;
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* kills, combo, shield                                                                             */
/* ------------------------------------------------------------------------------------------------ */

/* Called whenever an enemy dies (bullet or shockwave): combo, points, drop chance, event counters. */
static void award_kill(time_shooter_State *s, const ts_Enemy *e) {
    int base = e->kind == TS_BRUTE ? BRUTE_POINTS : NORMAL_POINTS;
    int pts = base * time_shooter_multiplier(s); /* multiplier BEFORE this kill joins the chain */
    s->chain++;
    s->combo_timer = TS_COMBO_WINDOW;
    s->points += pts;
    s->kills++;
    s->last_kill = e->pos;
    s->last_kill_kind = e->kind;
    s->last_kill_points = pts;
    if (rng_chance(&s->rng, KILL_DROP_CHANCE))
        spawn_pickup(s, rng_range(&s->rng, 0, TS_PICK_COUNT - 1), e->pos);
}

/* One point of damage. Returns true when the enemy died. */
static bool damage_enemy(time_shooter_State *s, ts_Enemy *e) {
    e->hp--;
    if (e->hp > 0) {
        e->hurt = 0.15f;
        s->last_brute_hit = e->pos;
        s->brute_hit_events++;
        return false;
    }
    e->alive = false;
    award_kill(s, e);
    return true;
}

/* The shield pops: everything close to the player dies (brutes lose 1 hp and are shoved back). */
static void shockwave(time_shooter_State *s) {
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        ts_Enemy *e = &s->enemies[i];
        if (!e->alive || vec2_dist(e->pos, s->player) > TS_SHOCK_R + time_shooter_enemy_radius(e->kind))
            continue;
        if (!damage_enemy(s, e)) { /* a survivor: push it out of the ring so it cannot sit on the player */
            Vec2 away = vec2_norm(vec2_sub(e->pos, s->player));
            if (away.x == 0.0f && away.y == 0.0f)
                away = vec2(1.0f, 0.0f);
            e->pos = vec2_add(s->player, vec2_scale(away, TS_SHOCK_R + time_shooter_enemy_radius(e->kind)));
        }
    }
    for (int i = 0; i < TS_MAX_BULLETS; i++) /* enemy bullets in the ring vanish too */
        if (s->bullets[i].alive && s->bullets[i].from_enemy &&
            vec2_dist(s->bullets[i].pos, s->player) <= TS_SHOCK_R)
            s->bullets[i].alive = false;
}

/* Something lethal touched the player. The shield absorbs one; without it the run ends. */
static void player_hit(time_shooter_State *s) {
    if (s->invuln > 0.0f)
        return;
    if (s->shield) {
        s->shield = false;
        s->invuln = TS_INVULN_TIME;
        s->hit_events++;
        s->last_hit = s->player;
        shockwave(s);
        return;
    }
    s->over = true;
}

/* ------------------------------------------------------------------------------------------------ */
/* player actions (real time)                                                                       */
/* ------------------------------------------------------------------------------------------------ */

static void move_player(time_shooter_State *s, const ArcadeInput *in, float dt) {
    Vec2 move = vec2(in->move_x, in->move_y);
    if (vec2_len(move) <= 0.1f)
        return;
    s->player = vec2_add(s->player, vec2_scale(vec2_norm(move), PLAYER_SPEED * dt));
    s->player.x = arc_clampf(s->player.x, TS_PLAYER_R, ARC_SCREEN_W - TS_PLAYER_R);
    s->player.y = arc_clampf(s->player.y, TS_TOP_MARGIN + TS_PLAYER_R, ARC_SCREEN_H - TS_PLAYER_R);
}

/* One shot: costs one ammo. A full bullet pool or an empty magazine means no shot (returns false). */
static bool fire_bullet(time_shooter_State *s, Vec2 target) {
    if (s->ammo <= 0) {
        s->dry_events++;
        return false;
    }
    Vec2 dir = vec2_norm(vec2_sub(target, s->player));
    if (dir.x == 0.0f && dir.y == 0.0f)
        dir = vec2(1.0f, 0.0f);
    ts_Bullet *b = add_bullet(s, s->player, vec2_scale(dir, BULLET_SPEED), false);
    if (b == NULL)
        return false;
    if (s->pierce_shots > 0) {
        s->pierce_shots--;
        b->pierce = true;
        b->hits_left = 3;
    }
    s->ammo--;
    s->shot_events++;
    return true;
}

static void try_fire(time_shooter_State *s, const ArcadeInput *in) {
    if (!(in->fire_pressed || in->fire) || s->cooldown > 0.0f)
        return;
    bool shot = fire_bullet(s, vec2(in->aim_x, in->aim_y));
    s->cooldown = FIRE_COOLDOWN; /* a dry click also waits, so holding the button does not spam clicks */
    if (shot)
        s->burst = FIRE_BURST; /* a real shot lets time run for a moment so it can land; a click does not */
}

/* Space: freeze the world completely for a while. Only in a fight (no point in wasting it on a banner). */
static void try_stasis(time_shooter_State *s, const ArcadeInput *in) {
    if (!in->action_pressed || s->stasis_charges <= 0 || s->stasis_left > 0.0f ||
        s->wave_state != TS_WAVE_FIGHT)
        return;
    s->stasis_charges--;
    s->stasis_left = TS_STASIS_TIME;
    s->stasis_events++;
}

/* ------------------------------------------------------------------------------------------------ */
/* the world (world time: everything below uses wdt, never dt)                                      */
/* ------------------------------------------------------------------------------------------------ */

static void update_dasher(time_shooter_State *s, ts_Enemy *e, float wdt) {
    switch (e->phase) {
    case TS_PHASE_WALK: {
        Vec2 dir = vec2_norm(vec2_sub(s->player, e->pos));
        e->pos = vec2_add(e->pos, vec2_scale(dir, e->speed * wdt));
        if (vec2_dist(e->pos, s->player) < DASHER_TRIGGER) { /* lock the line NOW: the tell */
            e->phase = TS_PHASE_WINDUP;
            e->timer = DASHER_WINDUP;
            e->dir = dir.x == 0.0f && dir.y == 0.0f ? vec2(1.0f, 0.0f) : dir;
        }
        break;
    }
    case TS_PHASE_WINDUP:
        e->timer -= wdt;
        if (e->timer <= 0.0f) {
            e->phase = TS_PHASE_DASH;
            e->timer = DASHER_DASH;
        }
        break;
    case TS_PHASE_DASH:
        e->pos = vec2_add(e->pos, vec2_scale(e->dir, DASHER_DASH_SPEED * wdt));
        e->pos.x = arc_clampf(e->pos.x, 0.0f, (float)ARC_SCREEN_W);
        e->pos.y = arc_clampf(e->pos.y, TS_TOP_MARGIN, (float)ARC_SCREEN_H);
        e->timer -= wdt;
        if (e->timer <= 0.0f) {
            e->phase = TS_PHASE_RECOVER;
            e->timer = DASHER_RECOVER;
        }
        break;
    default: /* TS_PHASE_RECOVER */
        e->timer -= wdt;
        if (e->timer <= 0.0f)
            e->phase = TS_PHASE_WALK;
        break;
    }
}

static void update_shooter(time_shooter_State *s, ts_Enemy *e, float wdt) {
    float d = vec2_dist(e->pos, s->player);
    Vec2 toward = vec2_norm(vec2_sub(s->player, e->pos));
    if (d > SHOOTER_FAR)
        e->pos = vec2_add(e->pos, vec2_scale(toward, e->speed * wdt));
    else if (d < SHOOTER_NEAR)
        e->pos = vec2_sub(e->pos, vec2_scale(toward, e->speed * wdt));
    e->pos.x = arc_clampf(e->pos.x, 0.0f, (float)ARC_SCREEN_W);
    e->pos.y = arc_clampf(e->pos.y, TS_TOP_MARGIN, (float)ARC_SCREEN_H);

    e->timer -= wdt;
    if (e->timer > 0.0f)
        return;
    /* aimed at where the player is NOW: the bullet then hangs in the air while you stand still */
    Vec2 aim = vec2_norm(vec2_sub(s->player, e->pos));
    if (aim.x == 0.0f && aim.y == 0.0f)
        aim = vec2(1.0f, 0.0f);
    if (add_bullet(s, e->pos, vec2_scale(aim, ENEMY_BULLET_SPEED), true) != NULL)
        e->timer = time_shooter_shot_interval(s->wave);
    else
        e->timer = 0.3f; /* the pool is full: try again very soon */
}

static void update_enemy(time_shooter_State *s, ts_Enemy *e, float wdt) {
    switch (e->kind) {
    case TS_DASHER:
        update_dasher(s, e, wdt);
        break;
    case TS_SHOOTER:
        update_shooter(s, e, wdt);
        break;
    default: { /* chaser and brute: walk straight at the player */
        Vec2 dir = vec2_norm(vec2_sub(s->player, e->pos));
        e->pos = vec2_add(e->pos, vec2_scale(dir, e->speed * wdt));
        break;
    }
    }
}

/* Overlapping enemies slide apart (slowly, in world time) so a crowd never stacks into a single dot. */
static void separate_enemies(time_shooter_State *s, float wdt) {
    float rate = arc_minf(1.0f, SEPARATION_RATE * wdt);
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        ts_Enemy *a = &s->enemies[i];
        if (!a->alive)
            continue;
        for (int j = i + 1; j < TS_MAX_ENEMIES; j++) {
            ts_Enemy *b = &s->enemies[j];
            if (!b->alive)
                continue;
            if ((a->kind == TS_DASHER && a->phase == TS_PHASE_DASH) ||
                (b->kind == TS_DASHER && b->phase == TS_PHASE_DASH))
                continue; /* a dashing enemy is a missile, it does not get shoved */
            float min_d = time_shooter_enemy_radius(a->kind) + time_shooter_enemy_radius(b->kind);
            Vec2 delta = vec2_sub(b->pos, a->pos);
            float d = vec2_len(delta);
            if (d >= min_d)
                continue;
            Vec2 dir = d > 0.0001f
                           ? vec2_scale(delta, 1.0f / d)
                           : vec2(i % 2 == 0 ? 1.0f : -1.0f, 0.0f); /* exactly stacked: split sideways */
            float push = (min_d - d) * 0.5f * rate;
            a->pos = vec2_sub(a->pos, vec2_scale(dir, push));
            b->pos = vec2_add(b->pos, vec2_scale(dir, push));
        }
    }
}

static bool outside_arena(Vec2 p) {
    return p.x < -20.0f || p.x > ARC_SCREEN_W + 20.0f || p.y < TS_TOP_MARGIN - 20.0f ||
           p.y > ARC_SCREEN_H + 20.0f;
}

/* A player bullet against every enemy. A piercing bullet keeps going until hits_left runs out. */
static void bullet_vs_enemies(time_shooter_State *s, ts_Bullet *bl) {
    for (int i = 0; i < TS_MAX_ENEMIES && bl->alive; i++) {
        ts_Enemy *e = &s->enemies[i];
        if (!e->alive || bl->last_hit == i)
            continue;
        if (!arc_circles_overlap(bl->pos, TS_BULLET_R, e->pos, time_shooter_enemy_radius(e->kind)))
            continue;
        bl->last_hit = i;
        damage_enemy(s, e);
        bl->hits_left--;
        if (bl->hits_left <= 0)
            bl->alive = false;
    }
}

/* A player bullet that meets an enemy bullet destroys it (+10 points). */
static void bullet_vs_enemy_bullets(time_shooter_State *s, ts_Bullet *bl) {
    for (int i = 0; i < TS_MAX_BULLETS && bl->alive; i++) {
        ts_Bullet *eb = &s->bullets[i];
        if (!eb->alive || !eb->from_enemy)
            continue;
        if (!arc_circles_overlap(bl->pos, TS_BULLET_R, eb->pos, ENEMY_BULLET_R))
            continue;
        eb->alive = false;
        s->points += CANCEL_POINTS;
        s->cancel_events++;
        s->last_cancel = eb->pos;
        bl->hits_left--;
        if (bl->hits_left <= 0)
            bl->alive = false;
    }
}

static void update_bullets(time_shooter_State *s, float wdt) {
    for (int i = 0; i < TS_MAX_BULLETS; i++) {
        ts_Bullet *bl = &s->bullets[i];
        if (!bl->alive)
            continue;
        bl->pos = vec2_add(bl->pos, vec2_scale(bl->vel, wdt));
        if (outside_arena(bl->pos))
            bl->alive = false;
    }
    for (int i = 0; i < TS_MAX_BULLETS; i++) {
        ts_Bullet *bl = &s->bullets[i];
        if (!bl->alive || bl->from_enemy)
            continue;
        bullet_vs_enemies(s, bl);
        bullet_vs_enemy_bullets(s, bl);
    }
}

/* The player touches an enemy or an enemy bullet: the shield absorbs it, otherwise the run is over. */
static void check_player_contacts(time_shooter_State *s) {
    for (int i = 0; i < TS_MAX_ENEMIES && !s->over; i++) {
        const ts_Enemy *e = &s->enemies[i];
        if (e->alive &&
            arc_circles_overlap(e->pos, time_shooter_enemy_radius(e->kind), s->player, TS_PLAYER_R))
            player_hit(s);
    }
    for (int i = 0; i < TS_MAX_BULLETS && !s->over; i++) {
        ts_Bullet *b = &s->bullets[i];
        if (b->alive && b->from_enemy &&
            arc_circles_overlap(b->pos, ENEMY_BULLET_R, s->player, TS_PLAYER_R)) {
            b->alive = false; /* it is spent, shield or not */
            player_hit(s);
        }
    }
}

static void update_pickups(time_shooter_State *s, float wdt) {
    for (int i = 0; i < TS_MAX_PICKUPS; i++) {
        ts_Pickup *p = &s->pickups[i];
        if (!p->alive)
            continue;
        p->life -= wdt;
        if (p->life <= 0.0f) {
            p->alive = false;
            continue;
        }
        if (!arc_circles_overlap(p->pos, TS_PICKUP_R, s->player, TS_PLAYER_R))
            continue;
        p->alive = false;
        s->pickup_events++;
        s->last_pickup_kind = p->kind;
        if (p->kind == TS_PICK_STASIS)
            s->stasis_charges = arc_mini(TS_STASIS_MAX, s->stasis_charges + 1);
        else if (p->kind == TS_PICK_SHIELD)
            s->shield = true;
        else
            s->pierce_shots = arc_mini(TS_PIERCE_MAX, s->pierce_shots + 6);
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* waves                                                                                            */
/* ------------------------------------------------------------------------------------------------ */

static void begin_fight(time_shooter_State *s) {
    ts_Wave w = time_shooter_wave_def(s->wave);
    for (int k = 0; k < TS_KIND_COUNT; k++)
        s->queue[k] = w.counts[k];
    s->wave_state = TS_WAVE_FIGHT;
    s->spawn_timer = 0.5f;
}

/* Picks the next kind to spawn, weighted by how many of each are still queued. -1 = queue empty. */
static int pick_queued_kind(time_shooter_State *s) {
    int total = 0;
    for (int k = 0; k < TS_KIND_COUNT; k++)
        total += s->queue[k];
    if (total <= 0)
        return -1;
    int roll = rng_range(&s->rng, 0, total - 1);
    for (int k = 0; k < TS_KIND_COUNT; k++) {
        if (roll < s->queue[k])
            return k;
        roll -= s->queue[k];
    }
    return -1;
}

static int alive_enemies(const time_shooter_State *s) {
    int n = 0;
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        n += s->enemies[i].alive ? 1 : 0;
    return n;
}

/* The spawn clock is the one world thing that keeps a little real time: new enemies keep arriving at the
 * edges (4x slower) even while you stand still, so a player who never moves meets a growing crowd instead
 * of an endless, safe shooting gallery. Stasis stops it completely. */
static void update_spawns(time_shooter_State *s, float dt, float wdt) {
    float tick = s->stasis_left > 0.0f ? 0.0f : arc_maxf(wdt, dt * SPAWN_REAL_RATE);
    s->spawn_timer -= tick;
    if (s->spawn_timer > 0.0f || alive_enemies(s) >= TS_ALIVE_CAP)
        return;
    int kind = pick_queued_kind(s);
    if (kind < 0)
        return;
    spawn_enemy(s, kind);
    s->queue[kind]--;
    s->spawn_timer = time_shooter_wave_def(s->wave).gap;
}

/* The whole wave has spawned and nobody is left: bonus, a guaranteed pickup, then a breather. */
static void check_wave_cleared(time_shooter_State *s) {
    if (s->wave_state != TS_WAVE_FIGHT || time_shooter_enemies_left(s) > 0)
        return;
    s->last_clear_bonus = WAVE_BONUS * s->wave;
    s->points += s->last_clear_bonus;
    s->clear_events++;
    Vec2 spot = vec2(0, 0);
    for (int attempt = 0; attempt < 6; attempt++) {
        spot = vec2(rng_rangef(&s->rng, 120.0f, ARC_SCREEN_W - 120.0f),
                    rng_rangef(&s->rng, TS_TOP_MARGIN + 80.0f, ARC_SCREEN_H - 80.0f));
        if (vec2_dist(spot, s->player) > PICKUP_MIN_DIST)
            break;
    }
    spawn_pickup(s, s->pickup_rot % TS_PICK_COUNT, spot);
    s->pickup_rot++;
    s->wave_state = TS_WAVE_INTERMISSION;
    s->wave_timer = TS_INTERMISSION_TIME;
}

/* Banner and intermission are counted in REAL time: they are pauses in the action, not part of it. */
static void update_wave_clock(time_shooter_State *s, float dt) {
    if (s->wave_state == TS_WAVE_FIGHT)
        return;
    s->wave_timer -= dt;
    if (s->wave_timer > 0.0f)
        return;
    if (s->wave_state == TS_WAVE_BANNER)
        begin_fight(s);
    else
        start_wave_banner(s, s->wave + 1);
}

/* ------------------------------------------------------------------------------------------------ */
/* the step                                                                                         */
/* ------------------------------------------------------------------------------------------------ */

/* Stasis freezes at once (a snap), everything else eases: fast up, slower down. */
static void update_time_scale(time_shooter_State *s, bool moving, float dt) {
    if (s->stasis_left > 0.0f) {
        s->time_scale = 0.0f;
        return;
    }
    bool run = moving || s->burst > 0.0f || s->wave_state != TS_WAVE_FIGHT; /* banners and breathers run */
    s->time_scale = time_shooter_ease_scale(s->time_scale, run ? 1.0f : TS_IDLE_SCALE, dt);
}

static void update_ammo(time_shooter_State *s, float wdt) {
    if (s->ammo >= TS_AMMO_MAX) {
        s->ammo_timer = 0.0f;
        return;
    }
    s->ammo_timer += wdt;
    while (s->ammo_timer >= AMMO_REGEN && s->ammo < TS_AMMO_MAX) {
        s->ammo_timer -= AMMO_REGEN;
        s->ammo++;
    }
}

void time_shooter_step(time_shooter_State *s, const ArcadeInput *in, float dt) {
    if (s->over)
        return;

    /* 1. the player always lives in REAL time */
    bool moving = vec2_len(vec2(in->move_x, in->move_y)) > 0.1f;
    move_player(s, in, dt);
    s->cooldown = arc_maxf(0.0f, s->cooldown - dt);
    s->burst = arc_maxf(0.0f, s->burst - dt);
    s->invuln = arc_maxf(0.0f, s->invuln - dt);
    s->stasis_left = arc_maxf(0.0f, s->stasis_left - dt);
    try_stasis(s, in);
    try_fire(s, in);
    update_wave_clock(s, dt);

    /* 2. the world only advances as fast as the player acts */
    update_time_scale(s, moving, dt);
    float wdt = dt * s->time_scale;
    s->world_time += wdt;

    if (s->wave_state == TS_WAVE_FIGHT)
        update_spawns(s, dt, wdt);
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        ts_Enemy *e = &s->enemies[i];
        if (!e->alive)
            continue;
        e->hurt = arc_maxf(0.0f, e->hurt - dt);
        update_enemy(s, e, wdt);
    }
    separate_enemies(s, wdt);
    update_bullets(s, wdt);
    check_player_contacts(s); /* the player may walk into a frozen enemy, so this runs even at wdt = 0 */
    update_pickups(s, wdt);
    update_ammo(s, wdt);
    if (s->combo_timer > 0.0f) {
        s->combo_timer -= wdt;
        if (s->combo_timer <= 0.0f) {
            s->combo_timer = 0.0f;
            s->chain = 0;
        }
    }
    check_wave_cleared(s);
}

bool time_shooter_is_over(const time_shooter_State *s) {
    return s->over;
}

int time_shooter_score(const time_shooter_State *s) {
    return s->points + (int)s->world_time;
}
