/* Echo Maze - PURE game logic (no raylib). Owner: Member 2
 * Hook: the screen is black. Space sends out a sound wave (costs one battery charge): the walls it reaches
 * light up for a moment and stay as a dim memory. But sound travels both ways: blind hunters walk the maze
 * and RUN to every ping they hear. Find the green exit on each of 6 levels; sound is your eyes and your risk.
 */
#ifndef ECHO_MAZE_LOGIC_H
#define ECHO_MAZE_LOGIC_H

#include "arcade/common.h"
#include "arcade/input.h"
#include "arcade/mathx.h"
#include "arcade/rng.h"

#define EM_W 31 /* the biggest maze, in tiles; odd so the generator works on a lattice of odd coordinates */
#define EM_H 17
#define EM_TILE 40.0f
#define EM_LEVELS 6
#define EM_MAX_HUNTERS 6
#define EM_MAX_ITEMS 6
#define EM_MAX_CHARGES 9 /* the sonar battery never holds more than this */
#define EM_START_LIVES 3
#define EM_MAX_LIVES 5
#define EM_PING_SPEED 520.0f /* px/s: how fast the ring grows */
#define EM_PING_RANGE 720.0f /* px: how far a ping reaches */
#define EM_PING_COOLDOWN 1.0f
#define EM_REVEAL_TIME 3.0f   /* seconds a lit wall stays bright */
#define EM_BUMP_TIME 1.2f     /* seconds a wall you pushed against stays lit (dimly) */
#define EM_BLIP_TIME 1.4f     /* seconds a ping lets you see a hunter */
#define EM_HEAR_TILES 14      /* a hunter whose PATH to the ping is at most this long runs to it */
#define EM_AUDIBLE_TILES 9    /* you hear a hunter's footsteps when its path to you is at most this long */
#define EM_NOTICE_TILES 3     /* a hunter this close (by path) notices you and chases */
#define EM_GIVE_UP_TILES 7    /* a chasing hunter that stays farther than this (by path) ... */
#define EM_GIVE_UP_TIME 2.0f  /* ... for this many seconds gives up and starts searching */
#define EM_SEARCH_TIME 4.0f   /* seconds a hunter stands and listens at its goal */
#define EM_NOTICE_DELAY 0.8f  /* a hunter that notices you freezes this long before it runs */
#define EM_GLINT_TILES 3      /* batteries and the exit this close (by path) show without a ping */
#define EM_TRICKLE_TIME 12.0f /* seconds at 0 charges before one charge comes back */
#define EM_BATTERY_GAIN 2     /* charges one battery gives */
#define EM_INVULN_TIME 2.0f   /* seconds nothing can catch you after a respawn */

typedef enum em_HunterState {
    EM_PATROL = 0, /* slow walk toward a random goal tile */
    EM_ALERT,      /* heard a ping: runs to where it came from */
    EM_SEARCH,     /* stands still at the goal for a few seconds */
    EM_CHASE       /* knows where you are: follows the maze path to you */
} em_HunterState;

/* One level of the table: bigger maze, more hunters, fewer charges as you go deeper. */
typedef struct echo_maze_LevelDef {
    int mw, mh;         /* maze size in tiles (odd, at most EM_W x EM_H) */
    int hunters;        /* how many hunters walk it */
    int batteries;      /* how many battery pickups lie in dead ends */
    int charges;        /* sonar charges you start the level with */
    float hunter_speed; /* multiplies every hunter speed */
} echo_maze_LevelDef;

typedef struct echo_maze_Hunter {
    Vec2 pos;   /* pixels */
    int tx, ty; /* the tile it stands on (or is leaving) */
    int nx, ny; /* the tile it walks toward */
    int goal_x, goal_y;
    int state;        /* em_HunterState */
    float timer;      /* SEARCH: seconds left; CHASE: seconds it has been too far from you */
    float windup;     /* seconds it still stands frozen after noticing you */
    float blip;       /* seconds left that a ping lets you see it */
    float step_timer; /* counts up to the next footstep */
    float ripple;     /* seconds since its last footstep (the front-end draws a ripple while this is small) */
    int steps;        /* footstep counter: the front-end plays a thud when it changes */
    int dist;         /* path distance to the player in tiles (-1 = no path) */
    bool audible;     /* is it close enough to hear? */
} echo_maze_Hunter;

typedef struct echo_maze_Item {
    int tx, ty;
    bool taken;
    bool seen;  /* found once (by a ping or by walking close): remembered on the map */
    float glow; /* seconds left that a ping lit it up */
    bool glint; /* you are within 3 tiles of path length right now */
} echo_maze_Item;

typedef struct echo_maze_State {
    uint8_t wall[EM_H][EM_W]; /* 1 = wall, 0 = floor (only the top-left mw x mh corner is used) */
    float reveal[EM_H][EM_W]; /* seconds left that this wall tile stays visible */
    uint8_t seen[EM_H][EM_W]; /* map memory: 1 once a ping (or a bump) has shown this wall */
    float ping_dist[EM_H]
                   [EM_W];    /* for the ring in flight: distance at which it lights this wall, -1 = never */
    int pdist[EM_H][EM_W];    /* path length in tiles from the player's tile to every floor tile, -1 = wall */
    int player_tx, player_ty; /* the tile pdist was computed for */
    int mw, mh;               /* size of this level's maze */
    float ox, oy;             /* pixel position of tile (0,0): the maze is centred on the screen */
    int level;                /* 1 .. EM_LEVELS */
    int start_tx, start_ty, exit_tx, exit_ty;

    Vec2 player; /* pixels */
    Vec2 ping_origin;
    float ping_r;
    bool pinging;
    float ping_cooldown;
    int charges;
    float trickle; /* seconds spent at 0 charges: one charge comes back at EM_TRICKLE_TIME */
    float exit_glow;
    bool exit_seen; /* a ping (or walking close) found the exit: the map remembers it */
    bool exit_near; /* you are within EM_GLINT_TILES of path length of it right now */

    echo_maze_Item items[EM_MAX_ITEMS];
    int item_count;
    echo_maze_Hunter hunters[EM_MAX_HUNTERS];
    int hunter_count;
    float hunter_speed; /* this level's multiplier */
    int nearest_hunter; /* path distance of the closest hunter, -1 = none */

    int lives;
    float invuln;   /* seconds of protection after being caught */
    bool lost_life; /* lost a life on this level? (no "clean level" bonus then) */

    int pings;
    float time;       /* seconds since the run started */
    float level_time; /* seconds on this level */
    int score;        /* running score: it only goes up */
    bool won, lost;

    /* event counters: the front-end remembers the last value it saw (sounds, flashes, banners) */
    int ping_events, denied_events, battery_events, caught_events, level_events;
    Vec2 last_caught;
    int last_level_score, last_level_seconds;
    bool last_level_clean, last_level_gained_life;

    Rng rng;
} echo_maze_State;

void echo_maze_init(echo_maze_State *s, unsigned seed);
void echo_maze_step(echo_maze_State *s, const ArcadeInput *in, float dt);
bool echo_maze_is_over(const echo_maze_State *s);
int echo_maze_score(const echo_maze_State *s);

/* Helpers shared with the front-end and the tests. */
echo_maze_LevelDef echo_maze_level_def(int level);         /* the table row for level 1 .. EM_LEVELS */
void echo_maze_begin_level(echo_maze_State *s, int level); /* build a fresh maze, items and hunters */
Vec2 echo_maze_tile_center(const echo_maze_State *s, int tx, int ty);
void echo_maze_tile_of(const echo_maze_State *s, Vec2 p, int *tx, int *ty);
bool echo_maze_is_wall(const echo_maze_State *s, int tx, int ty);       /* outside the maze counts as wall */
bool echo_maze_los_clear(const echo_maze_State *s, Vec2 from, Vec2 to); /* no wall on the straight line */
int echo_maze_path_distance(const echo_maze_State *s, int ax, int ay, int bx, int by); /* tiles, -1 = none */
bool echo_maze_hunter_audible(
    int path_tiles); /* is a hunter this many path tiles away loud enough to hear? */

#endif
