/* Absorb and Grow - PURE game logic (no raylib). Owner: Member 6
 * Hook: you are a blob on an endless plane. Swallow anything clearly smaller than you, avoid anything clearly
 * bigger. The camera zooms out as you grow, and every time you reach a new stage a bigger blob shows up at
 * the edge of the screen: you are never the biggest, until you swallow the Maw. */
#ifndef ABSORB_GROW_LOGIC_H
#define ABSORB_GROW_LOGIC_H

#include "arcade/common.h"
#include "arcade/input.h"
#include "arcade/mathx.h"
#include "arcade/rng.h"

#define AG_MAX_BLOBS 120
#define AG_START_R 14.0f /* the radius you start with, and the floor it can never drop below */
#define AG_TIME 180.0f   /* seconds */
#define AG_STAGES 5
#define AG_MIN_BLOB_R 2.0f /* the smallest crumb, in world units */
#define AG_CHAIN_MAX 8
#define AG_CHAIN_WINDOW 1.2f /* seconds: swallow again before it runs out to keep the chain growing */
#define AG_DASH_MIN_R (AG_START_R * 1.15f) /* you must be bigger than this to afford a dash */
#define AG_DASH_COOLDOWN 1.4f              /* seconds between two dashes */

typedef enum ag_Kind {
    AG_DRIFTER = 0, /* calm: floats along */
    AG_PREY,        /* scared: flees from you inside its fear radius */
    AG_HUNTER,      /* chases you while it is bigger than you, inside its hunt radius */
    AG_SPIKY,       /* never edible: it hurts when touched (a predator when it is bigger than you) */
    AG_APEX,        /* the giant that shows up when you enter a new stage */
    AG_MAW          /* the final boss: swallow it to win */
} ag_Kind;

/* How a blob looks to the player right now (colours in the front-end, rules in the logic). */
typedef enum ag_Relation {
    AG_REL_SIMILAR = 0, /* harmless: neither side can swallow the other */
    AG_REL_EDIBLE,      /* you can swallow it */
    AG_REL_DANGER,      /* it can swallow you */
    AG_REL_HURTS        /* a spiky blob: never edible; touching it hurts, but it cannot swallow you */
} ag_Relation;

typedef struct ag_Blob {
    Vec2 pos, vel;
    Vec2 drift; /* the slow velocity it goes back to when nothing scares or attracts it */
    float r;
    float agility; /* share of YOUR speed it moves at while fleeing or chasing (0 = never acts) */
    float phase;   /* only for the front-end: wobble offset, so blobs do not pulse in unison */
    int kind;      /* ag_Kind */
} ag_Blob;

typedef struct absorb_grow_State {
    Vec2 pos; /* world position: the plane is endless */
    float r;
    Vec2 dir;   /* last non-zero movement direction (dash heads this way when you stand still) */
    Vec2 knock; /* knock-back velocity after a spike, fades out */
    ag_Blob blobs[AG_MAX_BLOBS];
    int stage; /* 0 .. AG_STAGES-1 */
    float time_left;
    int absorbed;
    int points; /* the score: only ever goes up while playing */
    int chain;  /* swallows in a row, each less than AG_CHAIN_WINDOW after the last */
    float chain_timer;
    float invuln;    /* seconds of spike immunity left */
    float dash_left; /* seconds of dash left */
    float dash_cd;   /* seconds until the next dash is allowed */
    bool over, won;

    /* event counters: the front-end remembers the last value it saw (particles, banners, sounds) */
    Vec2 last_absorb;
    float last_absorb_r;
    int last_absorb_kind;
    int absorb_events;
    Vec2 last_hurt;
    int hurt_events;
    int stage_events;
    int dash_events;
    Rng rng;
} absorb_grow_State;

void absorb_grow_init(absorb_grow_State *s, unsigned seed);
void absorb_grow_step(absorb_grow_State *s, const ArcadeInput *in, float dt);
bool absorb_grow_is_over(const absorb_grow_State *s);
int absorb_grow_score(const absorb_grow_State *s);

/* ---- pure helpers: the camera maths and the rules the front-end needs too ---- */
float absorb_grow_zoom(float r);        /* 1.0 at the start, strictly smaller as you grow ((START/r)^0.75) */
float absorb_grow_view_radius(float r); /* half the screen diagonal, in world units */
float absorb_grow_speed(float r);       /* your speed in world px/s: about the same on screen at any size */
float absorb_grow_stage_radius(int stage);
const char *absorb_grow_stage_name(int stage);
int absorb_grow_stage_of(float r);
int absorb_grow_swallow_points(float blob_r, int chain);
int absorb_grow_relation(float player_r,
                         const ag_Blob *b); /* ag_Relation: the one place the 1.1 rule lives */
const ag_Blob *absorb_grow_find(const absorb_grow_State *s, int kind); /* first blob of that kind, or NULL */

#endif
