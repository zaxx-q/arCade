#include "absorb_grow_logic.h"

/* ---- tunable numbers (GAME.md lists them all) ---- */
#define SCREEN_SPEED 210.0f  /* your speed ON SCREEN at the start, in px/s */
#define ZOOM_POWER 0.75f     /* zoom = (START / r)^0.75: you look bigger slowly, the world gets smaller */
#define HALF_DIAGONAL 734.0f /* half of the 1280x720 diagonal: what a view radius is in screen px */
#define SIZE_MARGIN 1.1f     /* "clearly bigger / smaller" means 10% */
#define OVERLAP 0.3f         /* how deep a blob's centre must be inside before it is swallowed */
#define EFFICIENCY 0.7f      /* share of a victim's area that you gain */
#define SPIKE_MIN_REL 0.25f  /* a spiky blob smaller than this share of you is too small to hurt */
#define SPIKE_AREA_LOSS 0.15f
#define SPIKE_INVULN 1.0f
#define DASH_COST 0.03f /* share of your area a dash burns */
#define DASH_MULT 2.3f
#define DASH_TIME 0.3f
#define APEX_FACTOR 2.6f /* an apex is this many times your radius when it shows up */
#define MAW_FACTOR 2.2f
#define STAGE_BONUS 500 /* x the stage number */
#define WIN_BONUS 2000
#define WIN_TIME_BONUS 20      /* per second left */
#define FEAR_VIEWS 0.40f       /* prey flee when you are closer than this share of the view radius */
#define HUNT_VIEWS 0.50f       /* hunters chase inside this share of the view radius */
#define HUNTER_BASE 0.3f       /* share of predators that actively hunt you in the first stage ... */
#define HUNTER_PER_STAGE 0.15f /* ... and how much it grows with every stage: early on they just drift */
#define BIG_HUNT_VIEWS 1.5f    /* apex and Maw notice you from much farther away */
#define DESPAWN_VIEWS 1.6f     /* blobs farther than this many view radii are recycled */
#define MIN_PIXELS 0.7f        /* a blob smaller than this on screen is invisible: recycle it */
#define STEER_RATE 4.0f        /* how fast a blob turns toward the velocity it wants (per second) */

/* Size of each class of blob, as a multiple of YOUR radius when it is made (so the world scales with you). */
#define CRUMB_MIN 0.08f
#define CRUMB_MAX 0.35f
#define FOOD_MIN 0.4f
#define FOOD_MAX 0.85f
#define SIMILAR_MIN 0.9f
#define SIMILAR_MAX 1.1f
#define PREDATOR_MIN 1.25f
#define PREDATOR_MAX 2.4f
#define SPIKY_MIN 0.5f
#define SPIKY_MAX 1.3f
#define GIANT_MIN 3.0f
#define GIANT_MAX 6.0f

/* The kinds of thing the world is made of. Each stage has its own mix (WEIGHTS below). */
enum { CLS_CRUMB, CLS_FOOD, CLS_SIMILAR, CLS_PREDATOR, CLS_SPIKY, CLS_GIANT, CLS_COUNT };

static const char *STAGE_NAMES[AG_STAGES] = {"PETRI DISH", "POND", "REEF", "DEEP SEA", "ABYSS"};
/* You enter stage k when your radius reaches STAGE_R[k]; each is about 2.5x the one before. */
static const float STAGE_R[AG_STAGES] = {0.0f, 34.0f, 85.0f, 210.0f, 520.0f};

/* Spawn weights per stage: more hunters and spikes as you go deeper. */
static const int WEIGHTS[AG_STAGES][CLS_COUNT] = {
    /* crumb food similar predator spiky giant */
    {38, 34, 8, 6, 1, 1},   /* petri dish */
    {30, 30, 8, 12, 5, 2},  /* pond */
    {26, 28, 8, 17, 9, 3},  /* reef */
    {22, 26, 8, 21, 13, 3}, /* deep sea */
    {18, 22, 8, 25, 17, 4}, /* abyss */
};

/* ------------------------------------------------------------------------------------------------ */
/* pure helpers                                                                                     */
/* ------------------------------------------------------------------------------------------------ */

float absorb_grow_zoom(float r) {
    return powf(AG_START_R / arc_maxf(r, AG_START_R), ZOOM_POWER);
}

float absorb_grow_view_radius(float r) {
    return HALF_DIAGONAL / absorb_grow_zoom(r);
}

/* A gentle slow-down for big blobs, but the speed on screen stays about the same at every size. */
float absorb_grow_speed(float r) {
    float slow = 1.0f / (1.0f + 0.08f * log2f(arc_maxf(r, AG_START_R) / AG_START_R));
    return SCREEN_SPEED * slow / absorb_grow_zoom(r);
}

float absorb_grow_stage_radius(int stage) {
    return STAGE_R[arc_clampi(stage, 0, AG_STAGES - 1)];
}

const char *absorb_grow_stage_name(int stage) {
    return STAGE_NAMES[arc_clampi(stage, 0, AG_STAGES - 1)];
}

int absorb_grow_stage_of(float r) {
    int stage = 0;
    for (int k = 1; k < AG_STAGES; k++)
        if (r >= STAGE_R[k])
            stage = k;
    return stage;
}

/* Bigger prey is worth more, and a running chain multiplies it. */
int absorb_grow_swallow_points(float blob_r, int chain) {
    return (int)(10.0f + 2.0f * blob_r) * arc_maxi(1, chain);
}

/* THE place where "clearly bigger" is decided: the logic and the colours in the front-end both call it. */
int absorb_grow_relation(float player_r, const ag_Blob *b) {
    if (b->r > player_r * SIZE_MARGIN)
        return AG_REL_DANGER; /* it can swallow you (a spiky blob too: bigger than you, it is just a predator)
                               */
    if (b->kind == AG_SPIKY)  /* never edible: it hurts, unless it is far too small to matter */
        return b->r >= player_r * SPIKE_MIN_REL ? AG_REL_HURTS : AG_REL_SIMILAR;
    if (player_r > b->r * SIZE_MARGIN)
        return AG_REL_EDIBLE;
    return AG_REL_SIMILAR;
}

const ag_Blob *absorb_grow_find(const absorb_grow_State *s, int kind) {
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        if (s->blobs[i].kind == kind)
            return &s->blobs[i];
    return NULL;
}

/* ------------------------------------------------------------------------------------------------ */
/* making blobs                                                                                     */
/* ------------------------------------------------------------------------------------------------ */

/* Gives a blob its kind, size and slow drift. The size is already in world units. */
static void fill_blob(absorb_grow_State *s, ag_Blob *b, int kind, float r) {
    float drift_speed = absorb_grow_speed(s->r) * rng_rangef(&s->rng, 0.03f, 0.16f);
    float angle = rng_rangef(&s->rng, 0.0f, ARC_TAU);
    b->kind = kind;
    b->r = arc_maxf(r, AG_MIN_BLOB_R);
    b->phase = rng_rangef(&s->rng, 0.0f, ARC_TAU);
    b->drift = vec2(cosf(angle) * drift_speed, sinf(angle) * drift_speed);
    b->vel = b->drift;
    switch (kind) {
    case AG_PREY:
        b->agility = rng_rangef(&s->rng, 0.45f, 0.75f);
        break;
    case AG_HUNTER:
        b->agility = rng_rangef(&s->rng, 0.65f, 0.85f);
        break;
    case AG_APEX:
        b->agility = 0.5f;
        break;
    case AG_MAW:
        b->agility = 0.55f;
        break;
    default:
        b->agility = 0.0f;
        break;
    }
}

/* Chooses what a new blob is, from the weights of the current stage. Sizes are RELATIVE to the player. */
static void roll_blob(absorb_grow_State *s, ag_Blob *b) {
    const int *w = WEIGHTS[s->stage];
    int total = 0;
    for (int c = 0; c < CLS_COUNT; c++)
        total += w[c];
    int roll = rng_range(&s->rng, 0, total - 1);
    int cls = 0;
    while (cls < CLS_COUNT - 1 && roll >= w[cls]) {
        roll -= w[cls];
        cls++;
    }
    int kind = AG_DRIFTER;
    float rel = 1.0f;
    switch (cls) {
    case CLS_CRUMB: /* constant small snacks: the feeding feel */
        rel = rng_rangef(&s->rng, CRUMB_MIN, CRUMB_MAX);
        break;
    case CLS_FOOD:
        rel = rng_rangef(&s->rng, FOOD_MIN, FOOD_MAX);
        kind = rng_chance(&s->rng, 0.5f) ? AG_PREY : AG_DRIFTER;
        break;
    case CLS_SIMILAR:
        rel = rng_rangef(&s->rng, SIMILAR_MIN, SIMILAR_MAX);
        break;
    case CLS_PREDATOR:
        rel = rng_rangef(&s->rng, PREDATOR_MIN, PREDATOR_MAX);
        kind = rng_chance(&s->rng, HUNTER_BASE + HUNTER_PER_STAGE * (float)s->stage) ? AG_HUNTER : AG_DRIFTER;
        break;
    case CLS_SPIKY:
        rel = rng_rangef(&s->rng, SPIKY_MIN, SPIKY_MAX);
        kind = AG_SPIKY;
        break;
    default: /* CLS_GIANT: rare, huge, slow */
        rel = rng_rangef(&s->rng, GIANT_MIN, GIANT_MAX);
        kind = rng_chance(&s->rng, 0.3f) ? AG_HUNTER : AG_DRIFTER;
        break;
    }
    fill_blob(s, b, kind, s->r * rel);
}

/* A spot just outside the view. While you move, half of the new blobs come from the way you are heading. */
static Vec2 ring_position(absorb_grow_State *s, float blob_r) {
    float angle = rng_rangef(&s->rng, 0.0f, ARC_TAU);
    if (vec2_len(s->dir) > 0.1f && rng_chance(&s->rng, 0.5f))
        angle = atan2f(s->dir.y, s->dir.x) + rng_rangef(&s->rng, -1.0f, 1.0f);
    float dist = absorb_grow_view_radius(s->r) * rng_rangef(&s->rng, 1.05f, 1.3f) + blob_r;
    return vec2_add(s->pos, vec2(cosf(angle) * dist, sinf(angle) * dist));
}

/* The slot becomes a brand-new ordinary blob arriving from outside the view. */
static void recycle_blob(absorb_grow_State *s, ag_Blob *b) {
    roll_blob(s, b);
    b->pos = ring_position(s, b->r);
}

/* A random spot inside the area around the player (used once, to fill the world at the start). */
static Vec2 start_position(absorb_grow_State *s, float blob_r) {
    float reach = absorb_grow_view_radius(s->r) * 1.25f;
    float keep_away = s->r * 10.0f + blob_r; /* nothing starts on top of you */
    Vec2 p = vec2(0, 0);
    for (int attempt = 0; attempt < 8; attempt++) {
        float angle = rng_rangef(&s->rng, 0.0f, ARC_TAU);
        float dist = reach * sqrtf(rng_rangef(&s->rng, 0.0f, 1.0f)); /* sqrt: even density over the disc */
        p = vec2_add(s->pos, vec2(cosf(angle) * dist, sinf(angle) * dist));
        if (vec2_dist(p, s->pos) > keep_away)
            break;
    }
    return p;
}

/* A stage entry: the giant takes the place of the blob that is farthest away (never another special one). */
static void spawn_special(absorb_grow_State *s, int kind, float r) {
    int slot = -1;
    float far = -1.0f;
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        const ag_Blob *b = &s->blobs[i];
        float d = vec2_dist(b->pos, s->pos);
        if (b->kind != AG_APEX && b->kind != AG_MAW && d > far) {
            far = d;
            slot = i;
        }
    }
    if (slot < 0)
        return;
    ag_Blob *b = &s->blobs[slot];
    fill_blob(s, b, kind, r);
    b->pos = ring_position(s, b->r);
    Vec2 toward = vec2_norm(vec2_sub(s->pos, b->pos)); /* it drifts in from the edge */
    b->vel = vec2_scale(toward, absorb_grow_speed(s->r) * b->agility);
}

void absorb_grow_init(absorb_grow_State *s, unsigned seed) {
    rng_seed(&s->rng, seed);
    s->pos = vec2(0.0f, 0.0f);
    s->r = AG_START_R;
    s->dir = vec2(0.0f, 0.0f);
    s->knock = vec2(0.0f, 0.0f);
    s->stage = 0;
    s->time_left = AG_TIME;
    s->absorbed = 0;
    s->points = 0;
    s->chain = 0;
    s->chain_timer = 0.0f;
    s->invuln = 0.0f;
    s->dash_left = 0.0f;
    s->dash_cd = 0.0f;
    s->over = s->won = false;
    s->last_absorb = s->pos;
    s->last_absorb_r = 0.0f;
    s->last_absorb_kind = AG_DRIFTER;
    s->absorb_events = 0;
    s->last_hurt = s->pos;
    s->hurt_events = 0;
    s->stage_events = 0;
    s->dash_events = 0;
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        roll_blob(s, &s->blobs[i]);
        s->blobs[i].pos = start_position(s, s->blobs[i].r);
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* the world                                                                                        */
/* ------------------------------------------------------------------------------------------------ */

/* A blob does not jump to a new velocity: it turns toward it, so fleeing and chasing look smooth. */
static void steer(ag_Blob *b, Vec2 wanted, float dt) {
    float k = arc_minf(1.0f, STEER_RATE * dt);
    b->vel = vec2_add(b->vel, vec2_scale(vec2_sub(wanted, b->vel), k));
}

/* What each kind does: drifters just float, prey run, hunters chase, the apex and Maw lumber after you. */
static void update_blob(absorb_grow_State *s, ag_Blob *b, float dt) {
    float your_speed = absorb_grow_speed(s->r);
    float view = absorb_grow_view_radius(s->r);
    Vec2 to_you = vec2_sub(s->pos, b->pos);
    float d = vec2_len(to_you);
    Vec2 toward = vec2_norm(to_you);
    bool bigger = absorb_grow_relation(s->r, b) == AG_REL_DANGER; /* it could swallow you */
    Vec2 wanted = b->drift;

    switch (b->kind) {
    case AG_PREY: /* scared: runs from you, slower than you, so you really have to hunt it */
        if (d < view * FEAR_VIEWS)
            wanted = vec2_scale(toward, -your_speed * b->agility);
        break;
    case AG_HUNTER: /* chases only while it is bigger: it loses interest outside its radius */
        if (bigger && d < view * HUNT_VIEWS)
            wanted = vec2_scale(toward, your_speed * b->agility);
        break;
    case AG_APEX:
    case AG_MAW:
        if (bigger && d < view * BIG_HUNT_VIEWS)
            wanted = vec2_scale(toward, your_speed * b->agility);
        else if (!bigger && d < view * FEAR_VIEWS) /* a giant you can eat flees, slowly */
            wanted = vec2_scale(toward, -your_speed * b->agility * 0.8f);
        break;
    default:
        break;
    }
    steer(b, wanted, dt);
    b->pos = vec2_add(b->pos, vec2_scale(b->vel, dt));
}

/* Too far away, or too small to see: the slot is reused. An apex or the Maw is moved back to the ring
 * instead. */
static void keep_blob_in_range(absorb_grow_State *s, ag_Blob *b) {
    float d = vec2_dist(b->pos, s->pos);
    bool far = d > absorb_grow_view_radius(s->r) * DESPAWN_VIEWS + b->r;
    if (b->kind == AG_APEX || b->kind == AG_MAW) {
        if (far) { /* the win must always stay reachable: it comes back, it never disappears */
            b->pos = ring_position(s, b->r);
            Vec2 toward = vec2_norm(vec2_sub(s->pos, b->pos));
            b->vel = vec2_scale(toward, absorb_grow_speed(s->r) * b->agility);
        }
        return;
    }
    if (far || b->r * absorb_grow_zoom(s->r) < MIN_PIXELS)
        recycle_blob(s, b);
}

/* You swallow a blob: areas add up (a bit is lost), the chain grows, the points come in. */
static void swallow(absorb_grow_State *s, ag_Blob *b) {
    s->r = sqrtf(s->r * s->r + EFFICIENCY * b->r * b->r);
    s->absorbed++;
    s->absorb_events++;
    s->last_absorb = b->pos;
    s->last_absorb_r = b->r;
    s->last_absorb_kind = b->kind;
    s->chain = s->chain_timer > 0.0f ? arc_mini(AG_CHAIN_MAX, s->chain + 1) : 1;
    s->chain_timer = AG_CHAIN_WINDOW;
    s->points += absorb_grow_swallow_points(b->r, s->chain);
    if (b->kind == AG_MAW) {
        s->won = s->over = true;
        s->points += WIN_BONUS + (int)(s->time_left * (float)WIN_TIME_BONUS);
        return;
    }
    recycle_blob(s, b);
}

/* A spike: lose 15% of your area (never below the start size), get thrown back, safe for a second. */
static void hurt_by_spike(absorb_grow_State *s, const ag_Blob *b) {
    float r2 = s->r * s->r * (1.0f - SPIKE_AREA_LOSS);
    s->r = arc_maxf(AG_START_R, sqrtf(r2));
    Vec2 away = vec2_norm(vec2_sub(s->pos, b->pos));
    if (away.x == 0.0f && away.y == 0.0f)
        away = vec2(1.0f, 0.0f);
    s->pos = vec2_add(b->pos, vec2_scale(away, (b->r + s->r) * 1.05f)); /* out of contact right away */
    s->knock = vec2_scale(away, absorb_grow_speed(s->r) * 1.5f);
    s->invuln = SPIKE_INVULN;
    s->hurt_events++;
    s->last_hurt = b->pos;
}

/* What happens between you and one blob this step. */
static void interact(absorb_grow_State *s, ag_Blob *b) {
    float d = vec2_dist(b->pos, s->pos);
    int rel = absorb_grow_relation(s->r, b);
    if (rel == AG_REL_EDIBLE && d < s->r - b->r * OVERLAP) {
        swallow(s, b);
    } else if (rel == AG_REL_DANGER && d < b->r - s->r * OVERLAP) {
        s->over = true; /* swallowed by something bigger */
    } else if (rel == AG_REL_HURTS && s->invuln <= 0.0f && d < s->r + b->r * 0.9f) {
        hurt_by_spike(s, b);
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* the player                                                                                       */
/* ------------------------------------------------------------------------------------------------ */

static void try_dash(absorb_grow_State *s, const ArcadeInput *in) {
    if (!in->action_pressed || s->dash_cd > 0.0f || s->r <= AG_DASH_MIN_R)
        return;
    if (vec2_len(s->dir) < 0.1f) /* never moved yet: no heading to dash along */
        return;
    s->r = sqrtf(s->r * s->r * (1.0f - DASH_COST)); /* a dash burns 3% of your area */
    s->dash_left = DASH_TIME;
    s->dash_cd = AG_DASH_COOLDOWN;
    s->dash_events++;
}

static void move_player(absorb_grow_State *s, const ArcadeInput *in, float dt) {
    Vec2 input = vec2_norm(vec2(in->move_x, in->move_y));
    if (input.x != 0.0f || input.y != 0.0f)
        s->dir = input;
    bool dashing = s->dash_left > 0.0f;
    Vec2 heading = dashing ? s->dir : input; /* a dash keeps its heading even if you let go of the stick */
    float speed = absorb_grow_speed(s->r) * (dashing ? DASH_MULT : 1.0f);
    s->pos = vec2_add(s->pos, vec2_scale(heading, speed * dt));
    s->pos = vec2_add(s->pos, vec2_scale(s->knock, dt));
    s->knock = vec2_scale(s->knock, arc_maxf(0.0f, 1.0f - 6.0f * dt)); /* the knock-back fades in ~0.2 s */
}

/* Entering a new stage: a bigger blob arrives from the edge of the screen. The last stage brings the Maw. */
static void check_stage(absorb_grow_State *s) {
    if (s->stage >= AG_STAGES - 1 || s->r < STAGE_R[s->stage + 1])
        return;
    s->stage++;
    s->stage_events++;
    s->points += STAGE_BONUS * s->stage;
    if (s->stage == AG_STAGES - 1)
        spawn_special(s, AG_MAW, s->r * MAW_FACTOR);
    else
        spawn_special(s, AG_APEX, s->r * APEX_FACTOR);
}

void absorb_grow_step(absorb_grow_State *s, const ArcadeInput *in, float dt) {
    if (s->over)
        return;
    s->time_left -= dt;
    s->invuln = arc_maxf(0.0f, s->invuln - dt);
    s->dash_left = arc_maxf(0.0f, s->dash_left - dt);
    s->dash_cd = arc_maxf(0.0f, s->dash_cd - dt);
    if (s->chain_timer > 0.0f) {
        s->chain_timer -= dt;
        if (s->chain_timer <= 0.0f) {
            s->chain_timer = 0.0f;
            s->chain = 0;
        }
    }

    move_player(s, in, dt);
    try_dash(s, in);

    for (int i = 0; i < AG_MAX_BLOBS && !s->over; i++) {
        ag_Blob *b = &s->blobs[i];
        update_blob(s, b, dt);
        interact(s, b);
        if (!s->over)
            keep_blob_in_range(s, b);
    }
    check_stage(s);
    if (s->time_left <= 0.0f && !s->over) {
        s->time_left = 0.0f;
        s->over = true;
    }
}

bool absorb_grow_is_over(const absorb_grow_State *s) {
    return s->over;
}

int absorb_grow_score(const absorb_grow_State *s) {
    return s->points;
}
