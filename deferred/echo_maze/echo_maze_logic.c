#include "echo_maze_logic.h"

#include <string.h>

#define PLAYER_R 10.0f
#define PLAYER_SPEED 170.0f
#define HUNTER_R 10.0f
#define HUNTER_PATROL_SPEED 55.0f /* px/s, before the level's multiplier */
#define HUNTER_ALERT_SPEED 95.0f
#define HUNTER_CHASE_SPEED 125.0f
#define FOOTSTEP_TIME 0.45f /* seconds between two footsteps of a walking hunter */
#define LOS_STEP 4.0f       /* px between the points a sight line is tested at (a tile is 40 px) */
#define MIN_SPAWN_TILES 14  /* hunters start at least this many path tiles away from the start */
#define MIN_BATTERY_TILES 6 /* batteries lie at least this many path tiles away from the start */
#define MAZE_TOP 38.0f      /* the maze is centred in the band under the HUD ... */
#define MAZE_BAND_H 680.0f  /* ... which is this tall */

static const int k_dx[4] = {1, 0, -1, 0};
static const int k_dy[4] = {0, 1, 0, -1};

/* The six levels. Deeper levels: a bigger maze, more hunters that move faster, and fewer charges. */
static const echo_maze_LevelDef k_levels[EM_LEVELS] = {
    /* mw  mh  hunters  batteries  charges  speed */
    {15, 9, 0, 2, 9, 1.00f},  /* 1: tutorial, nobody hunts you */
    {21, 11, 1, 3, 7, 1.00f}, /* 2 */
    {25, 13, 2, 4, 7, 1.00f}, /* 3 */
    {31, 15, 2, 4, 6, 1.10f}, /* 4 */
    {31, 17, 3, 5, 6, 1.10f}, /* 5 */
    {31, 17, 4, 6, 6, 1.15f}, /* 6 */
};

echo_maze_LevelDef echo_maze_level_def(int level) {
    return k_levels[arc_clampi(level, 1, EM_LEVELS) - 1];
}

/* ---------- tiles and walls ---------- */

Vec2 echo_maze_tile_center(const echo_maze_State *s, int tx, int ty) {
    return vec2(s->ox + ((float)tx + 0.5f) * EM_TILE, s->oy + ((float)ty + 0.5f) * EM_TILE);
}

void echo_maze_tile_of(const echo_maze_State *s, Vec2 p, int *tx, int *ty) {
    *tx = (int)floorf((p.x - s->ox) / EM_TILE);
    *ty = (int)floorf((p.y - s->oy) / EM_TILE);
}

bool echo_maze_is_wall(const echo_maze_State *s, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= s->mw || ty >= s->mh)
        return true;
    return s->wall[ty][tx] != 0;
}

static bool wall_at_px(const echo_maze_State *s, float px, float py) {
    int tx, ty;
    echo_maze_tile_of(s, vec2(px, py), &tx, &ty);
    return echo_maze_is_wall(s, tx, ty);
}

/* The player is a box of PLAYER_R around its centre: it is blocked when any corner is inside a wall. */
static bool blocked(const echo_maze_State *s, float x, float y) {
    return wall_at_px(s, x - PLAYER_R, y - PLAYER_R) || wall_at_px(s, x + PLAYER_R, y - PLAYER_R) ||
           wall_at_px(s, x - PLAYER_R, y + PLAYER_R) || wall_at_px(s, x + PLAYER_R, y + PLAYER_R);
}

/* No wall between the two points? Test a point every LOS_STEP pixels along the straight line. */
bool echo_maze_los_clear(const echo_maze_State *s, Vec2 from, Vec2 to) {
    float dist = vec2_dist(from, to);
    Vec2 dir = vec2_norm(vec2_sub(to, from));
    for (float d = 0.0f; d < dist; d += LOS_STEP) {
        Vec2 p = vec2_add(from, vec2_scale(dir, d));
        if (wall_at_px(s, p.x, p.y))
            return false;
    }
    return !wall_at_px(s, to.x, to.y);
}

/* An object (exit, battery, hunter) is "in sight" if the centre OR one of four points around it can be
 * reached. Testing only the centre line would miss things standing in a side branch. */
static bool object_in_sight(const echo_maze_State *s, Vec2 from, Vec2 p) {
    static const float k_off[5][2] = {{0, 0}, {-10, -10}, {10, -10}, {-10, 10}, {10, 10}};
    for (int i = 0; i < 5; i++)
        if (echo_maze_los_clear(s, from, vec2(p.x + k_off[i][0], p.y + k_off[i][1])))
            return true;
    return false;
}

/* ---------- breadth-first search (path distance in tiles) ---------- */

/* dist[y][x] = number of steps from (sx, sy) to (x, y) through floor tiles; -1 for walls. */
static void bfs(const echo_maze_State *s, int sx, int sy, int dist[EM_H][EM_W]) {
    int queue[EM_W * EM_H];
    int head = 0, tail = 0;
    for (int y = 0; y < EM_H; y++)
        for (int x = 0; x < EM_W; x++)
            dist[y][x] = -1;
    if (echo_maze_is_wall(s, sx, sy))
        return;
    dist[sy][sx] = 0;
    queue[tail++] = sy * EM_W + sx;
    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % EM_W, cy = cur / EM_W;
        for (int k = 0; k < 4; k++) {
            int nx = cx + k_dx[k], ny = cy + k_dy[k];
            if (echo_maze_is_wall(s, nx, ny) || dist[ny][nx] >= 0)
                continue;
            dist[ny][nx] = dist[cy][cx] + 1;
            queue[tail++] = ny * EM_W + nx;
        }
    }
}

int echo_maze_path_distance(const echo_maze_State *s, int ax, int ay, int bx, int by) {
    int d[EM_H][EM_W];
    bfs(s, ax, ay, d);
    if (echo_maze_is_wall(s, bx, by))
        return -1;
    return d[by][bx];
}

bool echo_maze_hunter_audible(int path_tiles) {
    return path_tiles >= 0 && path_tiles <= EM_AUDIBLE_TILES;
}

/* ---------- building a level ---------- */

/* Recursive backtracking: carve a random path, then back up and branch. Produces a "perfect" maze
 * (exactly one route between any two floor tiles) inside the mw x mh corner. Recursion depth <= number of
 * lattice cells ((mw/2) * (mh/2) <= 120). */
static void carve(echo_maze_State *s, int cx, int cy) {
    s->wall[cy][cx] = 0;
    int dirs[4] = {0, 1, 2, 3};
    for (int i = 3; i > 0; i--) { /* shuffle the 4 directions */
        int j = rng_range(&s->rng, 0, i), t = dirs[i];
        dirs[i] = dirs[j];
        dirs[j] = t;
    }
    for (int k = 0; k < 4; k++) {
        int nx = cx + k_dx[dirs[k]] * 2, ny = cy + k_dy[dirs[k]] * 2;
        if (nx < 1 || ny < 1 || nx > s->mw - 2 || ny > s->mh - 2)
            continue;
        if (s->wall[ny][nx] == 0)
            continue;                                        /* already visited */
        s->wall[cy + k_dy[dirs[k]]][cx + k_dx[dirs[k]]] = 0; /* knock down the wall between */
        carve(s, nx, ny);
    }
}

/* A random floor tile of this maze (falls back to the start tile if it somehow finds none). */
static void random_floor_tile(echo_maze_State *s, int *x, int *y) {
    for (int tries = 0; tries < 200; tries++) {
        int tx = rng_range(&s->rng, 1, s->mw - 2), ty = rng_range(&s->rng, 1, s->mh - 2);
        if (!echo_maze_is_wall(s, tx, ty)) {
            *x = tx;
            *y = ty;
            return;
        }
    }
    *x = s->start_tx;
    *y = s->start_ty;
}

static int floor_neighbours(const echo_maze_State *s, int x, int y) {
    int n = 0;
    for (int k = 0; k < 4; k++)
        if (!echo_maze_is_wall(s, x + k_dx[k], y + k_dy[k]))
            n++;
    return n;
}

/* Batteries lie in dead ends (floor tiles with one way in), far enough from the start. */
static void place_items(echo_maze_State *s, int count, int from_start[EM_H][EM_W]) {
    int cand[EM_W * EM_H];
    int n = 0;
    for (int y = 1; y < s->mh - 1; y++)
        for (int x = 1; x < s->mw - 1; x++) {
            bool is_exit = (x == s->exit_tx && y == s->exit_ty);
            if (!echo_maze_is_wall(s, x, y) && !is_exit && floor_neighbours(s, x, y) == 1 &&
                from_start[y][x] >= MIN_BATTERY_TILES)
                cand[n++] = y * EM_W + x;
        }
    count = arc_mini(count, arc_mini(n, EM_MAX_ITEMS));
    s->item_count = 0;
    for (int i = 0; i < count; i++) {
        int pick = rng_range(&s->rng, i, n - 1); /* draw without putting back */
        int t = cand[i];
        cand[i] = cand[pick];
        cand[pick] = t;
        echo_maze_Item *it = &s->items[s->item_count++];
        memset(it, 0, sizeof *it);
        it->tx = cand[i] % EM_W;
        it->ty = cand[i] / EM_W;
    }
}

/* (Re)place the hunters far from the start, patrolling toward random goals. Used when a level begins and
 * again after you are caught. */
static void place_hunters(echo_maze_State *s, int count) {
    int from_start[EM_H][EM_W];
    bfs(s, s->start_tx, s->start_ty, from_start);
    int deepest = 0;
    for (int y = 0; y < s->mh; y++)
        for (int x = 0; x < s->mw; x++)
            deepest = arc_maxi(deepest, from_start[y][x]);
    int min_dist = arc_mini(MIN_SPAWN_TILES, deepest / 2);

    s->hunter_count = count;
    for (int i = 0; i < count; i++) {
        echo_maze_Hunter *h = &s->hunters[i];
        memset(h, 0, sizeof *h);
        int tx = s->exit_tx, ty = s->exit_ty; /* fallback */
        for (int tries = 0; tries < 300; tries++) {
            int x, y;
            random_floor_tile(s, &x, &y);
            if (from_start[y][x] >= min_dist) {
                tx = x;
                ty = y;
                break;
            }
        }
        h->tx = h->nx = tx;
        h->ty = h->ny = ty;
        h->pos = echo_maze_tile_center(s, tx, ty);
        h->state = EM_PATROL;
        random_floor_tile(s, &h->goal_x, &h->goal_y);
        h->dist = -1;
    }
}

/* Recompute the path distances from the player's tile whenever the player changes tile (or when forced). */
static void refresh_player_paths(echo_maze_State *s, bool force) {
    int tx, ty;
    echo_maze_tile_of(s, s->player, &tx, &ty);
    if (force || tx != s->player_tx || ty != s->player_ty) {
        s->player_tx = tx;
        s->player_ty = ty;
        bfs(s, tx, ty, s->pdist);
    }
}

void echo_maze_begin_level(echo_maze_State *s, int level) {
    echo_maze_LevelDef def = echo_maze_level_def(level);
    s->level = arc_clampi(level, 1, EM_LEVELS);
    s->mw = def.mw;
    s->mh = def.mh;
    s->ox = ((float)ARC_SCREEN_W - (float)def.mw * EM_TILE) * 0.5f;
    s->oy = MAZE_TOP + (MAZE_BAND_H - (float)def.mh * EM_TILE) * 0.5f;
    for (int y = 0; y < EM_H; y++)
        for (int x = 0; x < EM_W; x++) {
            s->wall[y][x] = 1;
            s->reveal[y][x] = 0.0f;
            s->seen[y][x] = 0;
            s->ping_dist[y][x] = -1.0f;
            s->pdist[y][x] = -1;
        }
    carve(s, 1, 1);
    s->start_tx = 1;
    s->start_ty = 1;

    /* the exit is the floor tile with the longest walk from the start */
    int from_start[EM_H][EM_W];
    bfs(s, s->start_tx, s->start_ty, from_start);
    int deepest = -1;
    for (int y = 0; y < s->mh; y++)
        for (int x = 0; x < s->mw; x++)
            if (from_start[y][x] > deepest) {
                deepest = from_start[y][x];
                s->exit_tx = x;
                s->exit_ty = y;
            }

    s->player = echo_maze_tile_center(s, s->start_tx, s->start_ty);
    s->ping_origin = s->player;
    s->ping_r = 0.0f;
    s->pinging = false;
    s->ping_cooldown = 0.0f;
    s->charges = def.charges;
    s->trickle = 0.0f;
    s->exit_glow = 0.0f;
    s->exit_seen = false;
    s->exit_near = false;
    s->hunter_speed = def.hunter_speed;
    s->nearest_hunter = -1;
    s->invuln = 0.0f;
    s->lost_life = false;
    s->level_time = 0.0f;
    place_items(s, def.batteries, from_start);
    place_hunters(s, def.hunters);
    refresh_player_paths(s, true);
}

void echo_maze_init(echo_maze_State *s, unsigned seed) {
    memset(s, 0, sizeof *s);
    rng_seed(&s->rng, seed);
    s->lives = EM_START_LIVES;
    echo_maze_begin_level(s, 1);
}

/* ---------- the sonar ---------- */

/* How far from `from` does a ping first reach wall tile (tx, ty)? -1 = it cannot be reached.
 * A wall is touched where it borders a floor tile, so we test points just outside its faces (three along each
 * side) and its corners (the 8 neighbours around it); the nearest point with a clear sight line wins.
 * Walls behind other walls have no reachable point, so they stay dark. */
static float wall_hit_distance(const echo_maze_State *s, Vec2 from, int tx, int ty) {
    static const float k_frac[3] = {0.2f, 0.5f, 0.8f};
    float best = -1.0f;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (echo_maze_is_wall(s, tx + dx, ty + dy))
                continue; /* only floor neighbours give a surface the sound can reach */
            for (int f = 0; f < 3; f++) {
                float px = s->ox + ((float)tx + k_frac[f]) * EM_TILE;
                float py = s->oy + ((float)ty + k_frac[f]) * EM_TILE;
                if (dx > 0)
                    px = s->ox + (float)(tx + 1) * EM_TILE + 2.0f;
                if (dx < 0)
                    px = s->ox + (float)tx * EM_TILE - 2.0f;
                if (dy > 0)
                    py = s->oy + (float)(ty + 1) * EM_TILE + 2.0f;
                if (dy < 0)
                    py = s->oy + (float)ty * EM_TILE - 2.0f;
                float d = vec2_dist(from, vec2(px, py));
                if (d > EM_PING_RANGE || (best >= 0.0f && d >= best))
                    continue;
                if (echo_maze_los_clear(s, from, vec2(px, py)))
                    best = d;
            }
        }
    return best;
}

/* Start a ping: work out which walls it will reach (and when), and wake the hunters that can hear it. */
static void start_ping(echo_maze_State *s) {
    s->pinging = true;
    s->ping_origin = s->player;
    s->ping_r = 0.0f;
    s->ping_cooldown = EM_PING_COOLDOWN;
    s->charges--;
    s->pings++;
    s->ping_events++;
    for (int y = 0; y < EM_H; y++)
        for (int x = 0; x < EM_W; x++)
            s->ping_dist[y][x] = (y < s->mh && x < s->mw && s->wall[y][x])
                                     ? wall_hit_distance(s, s->ping_origin, x, y)
                                     : -1.0f;

    /* hunters whose walk to the ping is short enough hear it and run there (a chasing hunter already knows)
     */
    int heard[EM_H][EM_W];
    bfs(s, s->player_tx, s->player_ty, heard);
    for (int i = 0; i < s->hunter_count; i++) {
        echo_maze_Hunter *h = &s->hunters[i];
        int d = heard[h->ty][h->tx];
        if (h->state != EM_CHASE && d >= 0 && d <= EM_HEAR_TILES) {
            h->state = EM_ALERT;
            h->goal_x = s->player_tx;
            h->goal_y = s->player_ty;
        }
    }
}

/* Has the growing ring just passed this point? (between the old radius and the new one, and inside the range)
 */
static bool ring_crossed(const echo_maze_State *s, Vec2 p, float old_r) {
    float d = vec2_dist(s->ping_origin, p);
    return d > old_r && d <= s->ping_r && d <= EM_PING_RANGE;
}

static void advance_ping(echo_maze_State *s, float dt) {
    float old_r = s->ping_r;
    s->ping_r += EM_PING_SPEED * dt;

    /* walls light up (and are remembered) as the ring reaches them */
    for (int y = 0; y < s->mh; y++)
        for (int x = 0; x < s->mw; x++) {
            float d = s->ping_dist[y][x];
            if (d >= 0.0f && d <= s->ping_r) {
                s->reveal[y][x] = EM_REVEAL_TIME;
                s->seen[y][x] = 1;
                s->ping_dist[y][x] = -1.0f; /* lit once per ping */
            }
        }

    /* the exit, batteries and hunters light up when the ring crosses them and nothing blocks the way */
    Vec2 exit_pos = echo_maze_tile_center(s, s->exit_tx, s->exit_ty);
    if (ring_crossed(s, exit_pos, old_r) && object_in_sight(s, s->ping_origin, exit_pos)) {
        s->exit_glow = EM_REVEAL_TIME;
        s->exit_seen = true;
    }
    for (int i = 0; i < s->item_count; i++) {
        echo_maze_Item *it = &s->items[i];
        Vec2 p = echo_maze_tile_center(s, it->tx, it->ty);
        if (!it->taken && ring_crossed(s, p, old_r) && object_in_sight(s, s->ping_origin, p)) {
            it->glow = EM_REVEAL_TIME;
            it->seen = true;
        }
    }
    for (int i = 0; i < s->hunter_count; i++) {
        echo_maze_Hunter *h = &s->hunters[i];
        if (ring_crossed(s, h->pos, old_r) && object_in_sight(s, s->ping_origin, h->pos))
            h->blip = EM_BLIP_TIME;
    }
    if (s->ping_r > EM_PING_RANGE)
        s->pinging = false;
}

/* ---------- the player ---------- */

/* Pushing against a wall lights the tile you pushed (dimly, briefly): feeling your way along works without a
 * ping. */
static void light_blockers(echo_maze_State *s, float x, float y) {
    for (int i = 0; i < 4; i++) {
        int tx, ty;
        echo_maze_tile_of(s, vec2(x + ((i & 1) ? PLAYER_R : -PLAYER_R), y + ((i & 2) ? PLAYER_R : -PLAYER_R)),
                          &tx, &ty);
        if (tx >= 0 && ty >= 0 && tx < s->mw && ty < s->mh && s->wall[ty][tx])
            s->reveal[ty][tx] = arc_maxf(s->reveal[ty][tx], EM_BUMP_TIME);
    }
}

static void move_player(echo_maze_State *s, const ArcadeInput *in, float dt) {
    /* move one axis at a time so the player slides along walls */
    Vec2 dir = vec2_norm(vec2(in->move_x, in->move_y));
    float nx = s->player.x + dir.x * PLAYER_SPEED * dt;
    if (!blocked(s, nx, s->player.y))
        s->player.x = nx;
    else
        light_blockers(s, nx, s->player.y);
    float ny = s->player.y + dir.y * PLAYER_SPEED * dt;
    if (!blocked(s, s->player.x, ny))
        s->player.y = ny;
    else
        light_blockers(s, s->player.x, ny);
}

/* Space: send a ping if the battery has a charge and the last ping is over; otherwise the "dead" click. */
static void try_ping(echo_maze_State *s) {
    if (s->ping_cooldown > 0.0f)
        return;
    if (s->charges <= 0)
        s->denied_events++;
    else
        start_ping(s);
}

/* At 0 charges one comes back slowly, so you can never be stuck forever. */
static void trickle_charge(echo_maze_State *s, float dt) {
    if (s->charges > 0) {
        s->trickle = 0.0f;
        return;
    }
    s->trickle += dt;
    if (s->trickle >= EM_TRICKLE_TIME) {
        s->charges = 1;
        s->trickle = 0.0f;
    }
}

/* Batteries are picked up by stepping on them; batteries and the exit within a few tiles show without a ping.
 */
static void update_pickups(echo_maze_State *s) {
    for (int i = 0; i < s->item_count; i++) {
        echo_maze_Item *it = &s->items[i];
        if (it->taken)
            continue;
        int d = s->pdist[it->ty][it->tx];
        it->glint = (d >= 0 && d <= EM_GLINT_TILES);
        if (it->glint)
            it->seen = true;
        if (d == 0) {
            it->taken = true;
            it->glint = false;
            s->charges = arc_mini(EM_MAX_CHARGES, s->charges + EM_BATTERY_GAIN);
            s->battery_events++;
        }
    }
    int de = s->pdist[s->exit_ty][s->exit_tx];
    s->exit_near = (de >= 0 && de <= EM_GLINT_TILES);
    if (s->exit_near)
        s->exit_seen = true;
}

/* ---------- levels and score ---------- */

/* Reached the exit: score the level, then build the next one (or win after the last). */
static void finish_level(echo_maze_State *s) {
    int seconds = (int)s->level_time;
    int gained =
        arc_maxi(100, 800 + 120 * s->level - 6 * seconds) + 40 * s->charges + (s->lost_life ? 0 : 300);
    s->score += gained;
    s->last_level_score = gained;
    s->last_level_seconds = seconds;
    s->last_level_clean = !s->lost_life;
    s->last_level_gained_life = false;
    s->level_events++;
    if (s->level >= EM_LEVELS) {
        s->score += 1500 + 300 * s->lives;
        s->won = true;
        return;
    }
    if ((s->level == 3 || s->level == 5) && s->lives < EM_MAX_LIVES) {
        s->lives++;
        s->last_level_gained_life = true;
    }
    echo_maze_begin_level(s, s->level + 1);
}

/* ---------- hunters ---------- */

static float hunter_move_speed(const echo_maze_State *s, const echo_maze_Hunter *h) {
    float base = 0.0f; /* SEARCH: stands still */
    if (h->state == EM_PATROL)
        base = HUNTER_PATROL_SPEED;
    else if (h->state == EM_ALERT)
        base = HUNTER_ALERT_SPEED;
    else if (h->state == EM_CHASE)
        base = HUNTER_CHASE_SPEED;
    return base * s->hunter_speed;
}

/* The hunter stands on a tile centre: pick the next tile on the shortest walk to its goal. */
static void hunter_decide(echo_maze_State *s, echo_maze_Hunter *h) {
    if (h->state == EM_CHASE) { /* the goal follows the player */
        h->goal_x = s->player_tx;
        h->goal_y = s->player_ty;
    }
    h->nx = h->tx;
    h->ny = h->ty;
    if (h->tx == h->goal_x && h->ty == h->goal_y) {
        if (h->state == EM_ALERT) { /* arrived where the ping came from: stand and listen */
            h->state = EM_SEARCH;
            h->timer = EM_SEARCH_TIME;
            return;
        }
        if (h->state == EM_CHASE)
            return; /* on the player's tile: the walk toward the player itself is in update_hunter */
        random_floor_tile(s, &h->goal_x, &h->goal_y); /* patrol: choose somewhere new */
    }
    int d[EM_H][EM_W];
    bfs(s, h->goal_x, h->goal_y, d); /* distance to the goal from every tile: walk "downhill" */
    int best = d[h->ty][h->tx];
    for (int k = 0; k < 4; k++) {
        int x = h->tx + k_dx[k], y = h->ty + k_dy[k];
        if (d[y][x] >= 0 && d[y][x] < best) {
            best = d[y][x];
            h->nx = x;
            h->ny = y;
        }
    }
}

static void update_hunter(echo_maze_State *s, echo_maze_Hunter *h, float dt) {
    h->blip = arc_maxf(0.0f, h->blip - dt);
    h->ripple += dt;
    h->dist = s->pdist[h->ty][h->tx];
    h->audible = echo_maze_hunter_audible(h->dist);

    /* state changes */
    if (h->state != EM_CHASE && s->invuln <= 0.0f && h->dist >= 0 && h->dist <= EM_NOTICE_TILES) {
        h->state = EM_CHASE; /* too close: it notices you, freezes for a moment, then runs */
        h->timer = 0.0f;
        h->windup = EM_NOTICE_DELAY;
    }
    if (h->state == EM_CHASE) {
        if (h->dist < 0 || h->dist > EM_GIVE_UP_TILES)
            h->timer += dt; /* you are getting away */
        else
            h->timer = 0.0f;
        if (h->timer >= EM_GIVE_UP_TIME) {
            h->state = EM_SEARCH;
            h->timer = EM_SEARCH_TIME;
        }
    } else if (h->state == EM_SEARCH) {
        h->timer -= dt;
        if (h->timer <= 0.0f) {
            h->state = EM_PATROL;
            random_floor_tile(s, &h->goal_x, &h->goal_y);
        }
    }

    /* walk */
    float speed = hunter_move_speed(s, h);
    if (h->windup > 0.0f) {
        h->windup = arc_maxf(0.0f, h->windup - dt);
        speed = 0.0f;
    }
    if (speed <= 0.0f)
        return;
    if (h->nx == h->tx && h->ny == h->ty)
        hunter_decide(s, h);
    Vec2 target = echo_maze_tile_center(s, h->nx, h->ny);
    if (h->state == EM_CHASE && h->nx == h->tx && h->ny == h->ty)
        target = s->player; /* same tile as the player: go straight for them */
    Vec2 to = vec2_sub(target, h->pos);
    float len = vec2_len(to), step = speed * dt;
    if (len <= step) {
        h->pos = target;
        h->tx = h->nx;
        h->ty = h->ny;
    } else {
        h->pos = vec2_add(h->pos, vec2_scale(to, step / len));
    }
    if (len > 0.001f) {
        h->step_timer += dt;
        if (h->step_timer >= FOOTSTEP_TIME) {
            h->step_timer -= FOOTSTEP_TIME;
            h->steps++;
            h->ripple = 0.0f;
        }
    }
}

/* Caught: lose a life, go back to the start, hunters are put far away again, 2 seconds of protection. */
static void catch_player(echo_maze_State *s) {
    s->lives--;
    s->caught_events++;
    s->last_caught = s->player;
    s->lost_life = true;
    if (s->lives <= 0) {
        s->lives = 0;
        s->lost = true;
        return;
    }
    s->player = echo_maze_tile_center(s, s->start_tx, s->start_ty);
    s->pinging = false;
    s->invuln = EM_INVULN_TIME;
    refresh_player_paths(s, true);
    place_hunters(s, s->hunter_count);
}

/* ---------- one step ---------- */

void echo_maze_step(echo_maze_State *s, const ArcadeInput *in, float dt) {
    if (echo_maze_is_over(s))
        return;
    s->time += dt;
    s->level_time += dt;
    s->ping_cooldown = arc_maxf(0.0f, s->ping_cooldown - dt);
    s->exit_glow = arc_maxf(0.0f, s->exit_glow - dt);
    s->invuln = arc_maxf(0.0f, s->invuln - dt);
    for (int y = 0; y < s->mh; y++)
        for (int x = 0; x < s->mw; x++)
            s->reveal[y][x] = arc_maxf(0.0f, s->reveal[y][x] - dt);
    for (int i = 0; i < s->item_count; i++)
        s->items[i].glow = arc_maxf(0.0f, s->items[i].glow - dt);

    move_player(s, in, dt);
    refresh_player_paths(s, false);
    if (in->action_pressed)
        try_ping(s);
    if (s->pinging)
        advance_ping(s, dt);
    trickle_charge(s, dt);
    update_pickups(s);
    if (s->player_tx == s->exit_tx && s->player_ty == s->exit_ty) {
        finish_level(s);
        return;
    }

    for (int i = 0; i < s->hunter_count; i++)
        update_hunter(s, &s->hunters[i], dt);
    if (s->invuln <= 0.0f)
        for (int i = 0; i < s->hunter_count; i++)
            if (vec2_dist(s->hunters[i].pos, s->player) < PLAYER_R + HUNTER_R) {
                catch_player(s);
                break;
            }
    s->nearest_hunter = -1;
    for (int i = 0; i < s->hunter_count; i++) {
        int d = s->hunters[i].dist;
        if (d >= 0 && (s->nearest_hunter < 0 || d < s->nearest_hunter))
            s->nearest_hunter = d;
    }
}

bool echo_maze_is_over(const echo_maze_State *s) {
    return s->won || s->lost;
}

/* The running score: it only ever goes up, so a game over still counts what you earned. */
int echo_maze_score(const echo_maze_State *s) {
    return s->score;
}
