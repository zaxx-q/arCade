/* Time Shooter - PURE game logic (no raylib). Owner: Member 1
 * Hook: time only moves when YOU move (or just fired). Stand still and the whole world freezes.
 * Space = Stasis: freeze it completely, even while you walk, and line up your shots for free. */
#ifndef TIME_SHOOTER_LOGIC_H
#define TIME_SHOOTER_LOGIC_H

#include "arcade/common.h"
#include "arcade/input.h"
#include "arcade/mathx.h"
#include "arcade/rng.h"

#define TS_MAX_ENEMIES 40
#define TS_MAX_BULLETS 64 /* player and enemy bullets share one pool */
#define TS_MAX_PICKUPS 4
#define TS_IDLE_SCALE 0.04f /* world speed while the player stands still */

#define TS_TOP_MARGIN 44.0f /* above this line is the HUD bar */
#define TS_PLAYER_R 14.0f
#define TS_BULLET_R 6.0f
#define TS_PICKUP_R 13.0f

#define TS_AMMO_MAX 6
#define TS_STASIS_MAX 3
#define TS_PIERCE_MAX 12
#define TS_STASIS_TIME 2.5f       /* real seconds one Stasis lasts */
#define TS_INVULN_TIME 1.0f       /* real seconds of safety after a shield absorbs a hit */
#define TS_SHOCK_R 130.0f         /* radius of the shield's shockwave */
#define TS_COMBO_WINDOW 1.8f      /* world seconds between two kills that still chain */
#define TS_COMBO_MAX_MULT 5       /* the score multiplier never goes above this */
#define TS_PICKUP_LIFE 12.0f      /* world seconds before a pickup fades away */
#define TS_BANNER_TIME 1.2f       /* real seconds of the "WAVE n" banner (nothing spawns) */
#define TS_INTERMISSION_TIME 3.0f /* real seconds of calm after a cleared wave */
#define TS_DASH_LENGTH                                                                                       \
    224.0f /* how far a dasher travels in one dash (0.4 world s x 560 px/s): the front-end draws the line */
#define TS_ALIVE_CAP 24 /* a wave never has more enemies alive than this */
#define TS_WAVE_ROWS 6  /* rows of the hand-written wave table (later waves repeat the last one) */

typedef enum ts_Kind { TS_CHASER = 0, TS_DASHER, TS_SHOOTER, TS_BRUTE, TS_KIND_COUNT } ts_Kind;

/* The dasher is a tiny state machine: walk, show the line (WINDUP), dash along it, recover. */
typedef enum ts_Phase { TS_PHASE_WALK = 0, TS_PHASE_WINDUP, TS_PHASE_DASH, TS_PHASE_RECOVER } ts_Phase;

typedef enum ts_PickupKind {
    TS_PICK_STASIS = 0,
    TS_PICK_SHIELD,
    TS_PICK_PIERCE,
    TS_PICK_COUNT
} ts_PickupKind;

typedef enum ts_WaveState {
    TS_WAVE_BANNER = 0,  /* the banner is on screen, nothing spawns */
    TS_WAVE_FIGHT,       /* the queue spawns by world-time gap */
    TS_WAVE_INTERMISSION /* wave cleared: time runs normally, nothing spawns, collect pickups */
} ts_WaveState;

typedef struct ts_Enemy {
    Vec2 pos;
    Vec2 dir;    /* dasher: the dash direction, locked when the windup starts */
    float speed; /* walking speed in px per WORLD second */
    float timer; /* dasher: world seconds left in the phase; shooter: world seconds to the next shot */
    float hurt;  /* real seconds of "just got hit" flash (brute), cosmetic */
    int kind;    /* ts_Kind */
    int phase;   /* ts_Phase (dasher only) */
    int hp;
    bool alive;
} ts_Enemy;

typedef struct ts_Bullet {
    Vec2 pos, vel;
    int hits_left; /* player bullets: enemies it can still pass through (1 = normal, 3 = piercing) */
    int last_hit;  /* index of the enemy it hit last, so a slow brute is not hit twice by one bullet */
    bool from_enemy;
    bool pierce; /* drawn differently */
    bool alive;
} ts_Bullet;

typedef struct ts_Pickup {
    Vec2 pos;
    float life; /* world seconds left */
    int kind;   /* ts_PickupKind */
    bool alive;
} ts_Pickup;

/* One row of the wave table: how many of each kind, and the world-time gap between two spawns. */
typedef struct ts_Wave {
    int counts[TS_KIND_COUNT];
    float gap;
} ts_Wave;

typedef struct time_shooter_State {
    Vec2 player;
    float time_scale; /* 0 = Stasis, TS_IDLE_SCALE = frozen, 1.0 = normal: eases smoothly between them */
    ts_Enemy enemies[TS_MAX_ENEMIES];
    ts_Bullet bullets[TS_MAX_BULLETS];
    ts_Pickup pickups[TS_MAX_PICKUPS];
    float spawn_timer, cooldown, burst;
    float world_time; /* seconds of WORLD time survived (frozen time does not count) */

    /* player resources */
    int ammo;         /* 0..TS_AMMO_MAX, refills only while the world runs */
    float ammo_timer; /* world seconds towards the next ammo */
    int stasis_charges;
    float stasis_left; /* real seconds of Stasis left, 0 = off */
    bool shield;
    float invuln; /* real seconds of invulnerability left */
    int pierce_shots;

    /* waves */
    int wave; /* 1, 2, 3 ... */
    int wave_state;
    float wave_timer;         /* real seconds left of a banner or an intermission */
    int queue[TS_KIND_COUNT]; /* enemies of this wave that have not spawned yet */
    int pickup_rot;           /* which pickup the next guaranteed drop is */

    /* score */
    int points; /* kill points + wave bonuses + cancelled bullets (score = points + whole world seconds) */
    int chain;  /* kills in the running combo */
    float combo_timer; /* world seconds left to chain another kill */
    int kills;

    /* event counters: the front-end remembers the last value it saw (juice, sounds, popups) */
    Vec2 last_kill;
    int last_kill_kind, last_kill_points;
    Vec2 last_hit; /* where a shield absorbed a hit */
    int hit_events;
    Vec2 last_cancel; /* where a player bullet shot down an enemy bullet */
    int cancel_events;
    Vec2 last_brute_hit; /* a brute lost hp but lived */
    int brute_hit_events;
    int shot_events, dry_events, stasis_events, pickup_events, last_pickup_kind;
    int wave_events;  /* +1 whenever a new wave banner starts (wave 1 included) */
    int clear_events; /* +1 whenever a wave is cleared */
    int last_clear_bonus;

    bool over;
    Rng rng;
} time_shooter_State;

void time_shooter_init(time_shooter_State *s, unsigned seed);
void time_shooter_step(time_shooter_State *s, const ArcadeInput *in, float dt);
bool time_shooter_is_over(const time_shooter_State *s);
int time_shooter_score(const time_shooter_State *s);

/* ---- small pure helpers (the front-end and the tests use them too) ---- */
float time_shooter_ease_scale(float current, float target, float dt); /* one smoothing step of time_scale */
float time_shooter_enemy_radius(int kind);
int time_shooter_enemy_hp(int kind);
ts_Wave time_shooter_wave_def(int wave);    /* the table row for wave n, scaled when n is past the table */
float time_shooter_wave_speed(int wave);    /* enemy speed multiplier of wave n: +4% per wave */
float time_shooter_shot_interval(int wave); /* seconds between a shooter's shots */
int time_shooter_multiplier(const time_shooter_State *s);   /* score multiplier of the NEXT kill, 1..5 */
int time_shooter_enemies_left(const time_shooter_State *s); /* alive + still queued */

#endif
