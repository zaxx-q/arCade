#include <string.h>

#include "arcade_test.h"
#include "echo_maze_logic.h"

static echo_maze_State g_s;

static ArcadeInput idle(void) {
    ArcadeInput in;
    arcade_input_clear(&in);
    return in;
}

static void run_steps(echo_maze_State *s, int frames) {
    ArcadeInput in = idle();
    for (int i = 0; i < frames; i++)
        echo_maze_step(s, &in, ARC_DT);
}

static void press_ping(echo_maze_State *s) {
    ArcadeInput in = idle();
    in.action_pressed = true;
    echo_maze_step(s, &in, ARC_DT);
}

static void stand_on(echo_maze_State *s, int tx, int ty) {
    s->player = echo_maze_tile_center(s, tx, ty);
}

/* ---------- helpers (no CHECK in here: CHECK returns from the test function) ---------- */

static int floor_count(const echo_maze_State *s) {
    int n = 0;
    for (int y = 0; y < EM_H; y++)
        for (int x = 0; x < EM_W; x++)
            if (!s->wall[y][x])
                n++;
    return n;
}

/* an independent flood fill (a stack, not the game's own breadth-first search): how many floor tiles can be
 * reached from (sx, sy)? */
static int reachable_floor(const echo_maze_State *s, int sx, int sy) {
    static bool seen[EM_H][EM_W];
    static int stack_x[EM_W * EM_H], stack_y[EM_W * EM_H];
    static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
    memset(seen, 0, sizeof(seen));
    int top = 0, count = 0;
    stack_x[top] = sx;
    stack_y[top++] = sy;
    seen[sy][sx] = true;
    while (top > 0) {
        int x = stack_x[--top], y = stack_y[top];
        count++;
        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx < 0 || ny < 0 || nx >= EM_W || ny >= EM_H || seen[ny][nx] || s->wall[ny][nx])
                continue;
            seen[ny][nx] = true;
            stack_x[top] = nx;
            stack_y[top++] = ny;
        }
    }
    return count;
}

static int open_sides(const echo_maze_State *s, int x, int y) {
    static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
    int n = 0;
    for (int k = 0; k < 4; k++)
        if (!echo_maze_is_wall(s, x + dx[k], y + dy[k]))
            n++;
    return n;
}

/* Replace the maze with two hand-made straight corridors (rows 1 and 5, the whole width) so a test knows
 * exactly what a ping can and cannot see. The player starts at the left end of row 1; the exit is at the far
 * end of row 5 (shut away from the player); there are no hunters and no batteries. */
static void corridor_map(echo_maze_State *s, int level) {
    echo_maze_init(s, 1);
    echo_maze_begin_level(s, level);
    for (int y = 0; y < EM_H; y++)
        for (int x = 0; x < EM_W; x++) {
            s->wall[y][x] = 1;
            s->reveal[y][x] = 0.0f;
            s->seen[y][x] = 0;
            s->ping_dist[y][x] = -1.0f;
        }
    for (int x = 1; x <= s->mw - 2; x++) {
        s->wall[1][x] = 0;
        s->wall[5][x] = 0;
    }
    s->start_tx = 1;
    s->start_ty = 1;
    s->exit_tx = s->mw - 2;
    s->exit_ty = 5;
    stand_on(s, 1, 1);
    s->item_count = 0;
    s->hunter_count = 0;
    s->player_tx = -1; /* make the game rebuild its path distances on the next step */
}

static void put_hunter(echo_maze_State *s, int i, int tx, int ty, int state) {
    echo_maze_Hunter *h = &s->hunters[i];
    memset(h, 0, sizeof *h);
    h->tx = h->nx = h->goal_x = tx;
    h->ty = h->ny = h->goal_y = ty;
    h->pos = echo_maze_tile_center(s, tx, ty);
    h->state = state;
    h->dist = -1;
    if (i >= s->hunter_count)
        s->hunter_count = i + 1;
}

/* ---------- the maze ---------- */

static void test_every_level_is_a_perfect_maze(void) {
    for (int level = 1; level <= EM_LEVELS; level++)
        for (unsigned seed = 1; seed <= 20; seed++) {
            echo_maze_init(&g_s, seed);
            echo_maze_begin_level(&g_s, level);
            echo_maze_LevelDef def = echo_maze_level_def(level);
            CHECK_EQ_INT(g_s.mw, def.mw);
            CHECK_EQ_INT(g_s.mh, def.mh);
            CHECK(def.mw % 2 == 1 && def.mh % 2 == 1 && def.mw <= EM_W && def.mh <= EM_H);
            for (int y = 0; y < EM_H; y++)
                for (int x = 0; x < EM_W; x++) {
                    bool border = (x == 0 || y == 0 || x == def.mw - 1 || y == def.mh - 1);
                    bool outside = (x >= def.mw || y >= def.mh);
                    if (border || outside)
                        CHECK(g_s.wall[y][x] == 1); /* solid border; nothing carved outside the maze */
                }
            int floors = floor_count(&g_s);
            CHECK_EQ_INT(floors,
                         2 * ((def.mw / 2) * (def.mh / 2)) - 1); /* rooms + passages: a tree, no loops */
            CHECK_EQ_INT(reachable_floor(&g_s, 1, 1), floors);   /* everything is connected */
            CHECK(g_s.wall[g_s.exit_ty][g_s.exit_tx] == 0);
        }
}

static void test_the_exit_is_the_deepest_tile(void) {
    for (int level = 1; level <= EM_LEVELS; level++)
        for (unsigned seed = 1; seed <= 6; seed++) {
            echo_maze_init(&g_s, seed);
            echo_maze_begin_level(&g_s, level);
            int best = 0;
            for (int y = 0; y < g_s.mh; y++)
                for (int x = 0; x < g_s.mw; x++)
                    if (!g_s.wall[y][x])
                        best =
                            arc_maxi(best, echo_maze_path_distance(&g_s, g_s.start_tx, g_s.start_ty, x, y));
            int to_exit = echo_maze_path_distance(&g_s, g_s.start_tx, g_s.start_ty, g_s.exit_tx, g_s.exit_ty);
            CHECK(to_exit > 0);
            CHECK_EQ_INT(to_exit, best); /* no tile is farther from the start than the exit */
        }
}

static void test_path_distance(void) {
    corridor_map(&g_s, 1);
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 1, 1, 13, 1), 12);
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 13, 1, 1, 1), 12);
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 1, 1, 1, 1), 0);
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 1, 1, 5, 5), -1);  /* the other corridor is shut away */
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 1, 1, 3, 3), -1);  /* a wall */
    CHECK_EQ_INT(echo_maze_path_distance(&g_s, 1, 1, -4, 2), -1); /* outside the maze */
}

static void test_same_seed_same_maze_and_run(void) {
    static echo_maze_State other;
    echo_maze_init(&g_s, 5);
    echo_maze_init(&other, 5);
    CHECK(memcmp(g_s.wall, other.wall, sizeof(g_s.wall)) == 0);
    echo_maze_init(&other, 6);
    CHECK(memcmp(g_s.wall, other.wall, sizeof(g_s.wall)) != 0);

    /* the same seed and the same input give the same run, hunters included */
    echo_maze_begin_level(&g_s, 5);
    echo_maze_init(&other, 5);
    echo_maze_begin_level(&other, 5);
    ArcadeMonkey a, b;
    arcade_monkey_init(&a, 11);
    arcade_monkey_init(&b, 11);
    for (int i = 0; i < 2000; i++) {
        ArcadeInput ia, ib;
        arcade_monkey_next(&a, &ia);
        arcade_monkey_next(&b, &ib);
        echo_maze_step(&g_s, &ia, ARC_DT);
        echo_maze_step(&other, &ib, ARC_DT);
    }
    CHECK_NEAR(g_s.player.x, other.player.x, 0.0001);
    CHECK_NEAR(g_s.player.y, other.player.y, 0.0001);
    CHECK_NEAR(g_s.hunters[0].pos.x, other.hunters[0].pos.x, 0.0001);
    CHECK_EQ_INT(g_s.lives, other.lives);
    CHECK_EQ_INT(g_s.charges, other.charges);
}

static void test_tile_and_pixel_conversions(void) {
    echo_maze_init(&g_s, 2);
    echo_maze_begin_level(&g_s, 3);
    for (int ty = 0; ty < g_s.mh; ty++)
        for (int tx = 0; tx < g_s.mw; tx++) {
            int rx, ry;
            echo_maze_tile_of(&g_s, echo_maze_tile_center(&g_s, tx, ty), &rx, &ry);
            CHECK(rx == tx && ry == ty);
        }
    CHECK(echo_maze_is_wall(&g_s, -1, 3));
    CHECK(echo_maze_is_wall(&g_s, 3, g_s.mh)); /* outside counts as wall */
    /* every level's maze is centred on the 1280 x 720 canvas */
    for (int level = 1; level <= EM_LEVELS; level++) {
        echo_maze_begin_level(&g_s, level);
        CHECK(g_s.ox >= 20.0f - 0.01f &&
              g_s.ox + (float)g_s.mw * EM_TILE <= (float)ARC_SCREEN_W - 20.0f + 0.01f);
        CHECK(g_s.oy >= 38.0f - 0.01f && g_s.oy + (float)g_s.mh * EM_TILE <= (float)ARC_SCREEN_H + 0.01f);
    }
}

static void test_levels_get_harder(void) {
    int last_hunters = -1, last_cells = 0;
    for (int level = 1; level <= EM_LEVELS; level++) {
        echo_maze_LevelDef def = echo_maze_level_def(level);
        CHECK(def.hunters >= last_hunters && def.hunters <= EM_MAX_HUNTERS);
        CHECK(def.mw * def.mh >= last_cells);
        CHECK(def.batteries <= EM_MAX_ITEMS);
        CHECK(def.charges >= 1 && def.charges <= EM_MAX_CHARGES);
        last_hunters = def.hunters;
        last_cells = def.mw * def.mh;
    }
    echo_maze_LevelDef first = echo_maze_level_def(1), last = echo_maze_level_def(EM_LEVELS);
    CHECK_EQ_INT(first.hunters, 0); /* the tutorial level has nobody hunting you */
    CHECK_EQ_INT(first.charges, 9);
    CHECK_EQ_INT(first.mw, 15);
    CHECK_EQ_INT(last.mw, 31);
    CHECK_EQ_INT(last.mh, 17);
    CHECK(last.hunters >= 4);
}

static void test_batteries_and_hunters_are_placed_sensibly(void) {
    for (int level = 1; level <= EM_LEVELS; level++)
        for (unsigned seed = 1; seed <= 10; seed++) {
            echo_maze_init(&g_s, seed);
            echo_maze_begin_level(&g_s, level);
            echo_maze_LevelDef def = echo_maze_level_def(level);
            CHECK_EQ_INT(g_s.item_count, def.batteries);
            CHECK_EQ_INT(g_s.hunter_count, def.hunters);
            CHECK_EQ_INT(g_s.charges, def.charges);
            for (int i = 0; i < g_s.item_count; i++) {
                const echo_maze_Item *it = &g_s.items[i];
                CHECK(!echo_maze_is_wall(&g_s, it->tx, it->ty));
                CHECK_EQ_INT(open_sides(&g_s, it->tx, it->ty), 1); /* a dead end */
                CHECK(!(it->tx == g_s.exit_tx && it->ty == g_s.exit_ty));
                CHECK(echo_maze_path_distance(&g_s, g_s.start_tx, g_s.start_ty, it->tx, it->ty) >= 6);
                for (int j = 0; j < i; j++)
                    CHECK(!(it->tx == g_s.items[j].tx && it->ty == g_s.items[j].ty)); /* no two on one tile */
            }
            int deepest = echo_maze_path_distance(&g_s, g_s.start_tx, g_s.start_ty, g_s.exit_tx, g_s.exit_ty);
            for (int i = 0; i < g_s.hunter_count; i++) {
                const echo_maze_Hunter *h = &g_s.hunters[i];
                CHECK(!echo_maze_is_wall(&g_s, h->tx, h->ty));
                CHECK(echo_maze_path_distance(&g_s, g_s.start_tx, g_s.start_ty, h->tx, h->ty) >=
                      arc_mini(14, deepest / 2)); /* nobody starts next to you */
            }
        }
}

/* ---------- the player ---------- */

static void test_player_cannot_enter_walls(void) {
    echo_maze_init(&g_s, 3);
    ArcadeInput in = idle();
    for (int k = 0; k < 4; k++) {
        in.move_x = (k == 0) ? 1.0f : (k == 2 ? -1.0f : 0.0f);
        in.move_y = (k == 1) ? 1.0f : (k == 3 ? -1.0f : 0.0f);
        for (int i = 0; i < 240; i++)
            echo_maze_step(&g_s, &in, ARC_DT);
        int tx, ty;
        echo_maze_tile_of(&g_s, g_s.player, &tx, &ty);
        CHECK(!echo_maze_is_wall(&g_s, tx, ty));
    }
}

static void test_pushing_a_wall_lights_it_dimly_for_a_moment(void) {
    echo_maze_init(&g_s, 3);
    ArcadeInput in = idle();
    in.move_x = -1.0f; /* the player starts at tile (1,1): the border wall is to the left */
    for (int i = 0; i < 30; i++)
        echo_maze_step(&g_s, &in, ARC_DT);
    CHECK(g_s.reveal[1][0] > 0.0f);
    CHECK(g_s.reveal[1][0] <= EM_BUMP_TIME + 0.0001f); /* dimmer than a ping */
    CHECK(g_s.seen[1][0] == 0);                        /* feeling a wall does not draw the map */
    run_steps(&g_s, 80);                               /* 1.33 s later it is dark again */
    CHECK_NEAR(g_s.reveal[1][0], 0.0, 0.0001);
}

/* ---------- the sonar ---------- */

static void test_ping_lights_every_visible_wall_in_a_long_corridor(void) {
    corridor_map(&g_s, 1); /* 13 floor tiles in a row: the far walls are seen at a grazing angle */
    press_ping(&g_s);
    run_steps(&g_s, 90); /* the ring has long passed everything */
    int lit = 0;
    for (int x = 1; x <= 13; x++) {
        lit += g_s.seen[0][x] ? 1 : 0; /* wall above the corridor */
        lit += g_s.seen[2][x] ? 1 : 0; /* wall below it */
    }
    CHECK_EQ_INT(lit, 26);       /* all 26 wall tiles that border the corridor */
    CHECK(g_s.seen[1][14] == 1); /* the end wall */
    CHECK(g_s.seen[1][0] == 1);  /* the wall behind the player */
    for (int x = 1; x <= 13; x++) {
        CHECK(g_s.seen[3][x] == 0); /* hidden behind the wall below the corridor */
        CHECK(g_s.seen[4][x] == 0); /* touches only the second corridor, which cannot be seen */
        CHECK(g_s.seen[6][x] == 0);
    }
}

static void test_ping_does_not_reach_past_its_range(void) {
    corridor_map(&g_s, 6); /* 29 floor tiles: 1120 px, longer than EM_PING_RANGE */
    press_ping(&g_s);
    run_steps(&g_s, 120);
    CHECK(g_s.seen[0][10] == 1); /* 360 px away */
    CHECK(g_s.seen[0][14] == 1); /* 520 px away */
    CHECK(g_s.seen[0][24] == 0); /* 920 px away: out of range */
    CHECK(g_s.seen[0][28] == 0);
    CHECK(!g_s.pinging); /* the ring has finished */
}

static void test_ring_timing_and_map_memory(void) {
    corridor_map(&g_s, 6);
    press_ping(&g_s);
    run_steps(&g_s, 2); /* the ring is about 35 px wide now */
    CHECK(g_s.pinging);
    CHECK(g_s.ping_r < 60.0f);
    CHECK(g_s.seen[0][1] == 1); /* the wall right next to you is already lit ... */
    CHECK(g_s.seen[0][8] == 0); /* ... the far one has to wait for the ring */
    run_steps(&g_s, 40);        /* 0.7 s: the ring reached 360+ px */
    CHECK(g_s.seen[0][8] == 1 && g_s.reveal[0][8] > 0.0f);
    run_steps(&g_s, 60 * 4); /* 4 more seconds: the light has faded ... */
    CHECK_NEAR(g_s.reveal[0][1], 0.0, 0.0001);
    CHECK(g_s.seen[0][1] == 1 && g_s.seen[0][8] == 1); /* ... but the map remembers */
}

static void test_ping_costs_a_charge_and_waits_for_the_cooldown(void) {
    echo_maze_init(&g_s, 2);
    CHECK_EQ_INT(g_s.charges, 9);
    ArcadeInput in = idle();
    in.action_pressed = true;
    for (int i = 0; i < 10; i++)
        echo_maze_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.pings, 1);   /* spamming within the cooldown does nothing ... */
    CHECK_EQ_INT(g_s.charges, 8); /* ... and costs nothing */
    CHECK_EQ_INT(g_s.ping_events, 1);
    for (int i = 0; i < 70; i++)
        echo_maze_step(&g_s, &in, ARC_DT);
    CHECK(g_s.pings >= 2);
    CHECK_EQ_INT(g_s.charges, 9 - g_s.pings);
}

static void test_no_ping_without_charges_and_one_trickles_back(void) {
    echo_maze_init(&g_s, 2);
    g_s.charges = 0;
    press_ping(&g_s);
    CHECK_EQ_INT(g_s.pings, 0);
    CHECK(!g_s.pinging);
    CHECK_EQ_INT(g_s.denied_events, 1); /* the front-end plays the dead click */
    CHECK_EQ_INT(g_s.charges, 0);
    run_steps(&g_s, (int)((EM_TRICKLE_TIME - 1.0f) * 60.0f));
    CHECK_EQ_INT(g_s.charges, 0); /* not yet */
    run_steps(&g_s, 120);
    CHECK_EQ_INT(g_s.charges, 1); /* after about 12 seconds one charge is back */
    press_ping(&g_s);
    CHECK_EQ_INT(g_s.pings, 1);
    CHECK_EQ_INT(g_s.charges, 0);
}

static void test_batteries_give_charges_up_to_the_cap(void) {
    echo_maze_init(&g_s, 7);
    CHECK(g_s.item_count >= 2);
    g_s.charges = 5;
    stand_on(&g_s, g_s.items[0].tx, g_s.items[0].ty);
    run_steps(&g_s, 1);
    CHECK(g_s.items[0].taken);
    CHECK_EQ_INT(g_s.charges, 5 + EM_BATTERY_GAIN);
    CHECK_EQ_INT(g_s.battery_events, 1);
    g_s.charges = EM_MAX_CHARGES - 1;
    stand_on(&g_s, g_s.items[1].tx, g_s.items[1].ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.charges, EM_MAX_CHARGES); /* never more than the cap */
    stand_on(&g_s, g_s.items[0].tx, g_s.items[0].ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.battery_events, 2); /* a taken battery is gone */
}

static void test_batteries_show_when_pinged_or_close_but_not_through_walls(void) {
    corridor_map(&g_s, 1);
    g_s.item_count = 3;
    g_s.items[0] = (echo_maze_Item){.tx = 10, .ty = 1};
    g_s.items[1] = (echo_maze_Item){.tx = 10, .ty = 5}; /* in the other corridor */
    g_s.items[2] = (echo_maze_Item){.tx = 3, .ty = 1};  /* 2 tiles away: close enough to feel */
    run_steps(&g_s, 1);
    CHECK(g_s.items[2].glint && g_s.items[2].seen);
    CHECK(!g_s.items[0].glint && !g_s.items[0].seen); /* 9 tiles: dark until pinged */
    press_ping(&g_s);
    run_steps(&g_s, 80);
    CHECK(g_s.items[0].seen);
    CHECK(!g_s.items[1].seen); /* behind walls: the ring never found it */
    CHECK(g_s.items[1].glow == 0.0f);
}

static void test_the_exit_shows_when_pinged_or_close(void) {
    corridor_map(&g_s, 1);
    g_s.exit_tx = 12;
    g_s.exit_ty = 1;
    run_steps(&g_s, 1);
    CHECK(!g_s.exit_seen && !g_s.exit_near);
    press_ping(&g_s);
    run_steps(&g_s, 80);
    CHECK(g_s.exit_seen);  /* the ring crossed it with a clear line of sight */
    corridor_map(&g_s, 1); /* exit shut away in the other corridor */
    press_ping(&g_s);
    run_steps(&g_s, 80);
    CHECK(!g_s.exit_seen);
    CHECK_NEAR(g_s.exit_glow, 0.0, 0.0001);
    g_s.exit_tx = 3;
    g_s.exit_ty = 1;
    run_steps(&g_s, 1);
    CHECK(g_s.exit_near && g_s.exit_seen); /* two tiles from it you can feel it */
}

static void test_sight_lines(void) {
    corridor_map(&g_s, 1);
    CHECK(echo_maze_los_clear(&g_s, echo_maze_tile_center(&g_s, 1, 1), echo_maze_tile_center(&g_s, 13, 1)));
    CHECK(!echo_maze_los_clear(&g_s, echo_maze_tile_center(&g_s, 1, 1), echo_maze_tile_center(&g_s, 1, 5)));
    CHECK(!echo_maze_los_clear(&g_s, echo_maze_tile_center(&g_s, 1, 1), echo_maze_tile_center(&g_s, 5, 3)));
    g_s.wall[1][7] = 1; /* a block in the corridor */
    CHECK(!echo_maze_los_clear(&g_s, echo_maze_tile_center(&g_s, 1, 1), echo_maze_tile_center(&g_s, 13, 1)));
    CHECK(echo_maze_los_clear(&g_s, echo_maze_tile_center(&g_s, 1, 1), echo_maze_tile_center(&g_s, 6, 1)));
}

/* ---------- the hunters ---------- */

static void test_ping_alerts_only_hunters_that_can_hear_it(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 10, 1, EM_PATROL); /* 9 tiles of path from the player: it hears */
    put_hunter(&g_s, 1, 20, 1, EM_PATROL); /* 19 tiles: too far */
    press_ping(&g_s);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_ALERT);
    CHECK(g_s.hunters[0].goal_x == 1 && g_s.hunters[0].goal_y == 1); /* it runs to where the ping came from */
    CHECK_EQ_INT(g_s.hunters[1].state, EM_PATROL);
    g_s.invuln = 1000.0f; /* so the test can watch the walk without being noticed or caught */
    int arrived_at = -1;
    for (int i = 0; i < 600 && arrived_at < 0; i++) {
        run_steps(&g_s, 1);
        if (g_s.hunters[0].state == EM_SEARCH)
            arrived_at = i;
    }
    CHECK(arrived_at > 0); /* it reached the goal (9 tiles at about 110 px/s is 3.3 s) */
    CHECK(g_s.hunters[0].tx == 1 && g_s.hunters[0].ty == 1);
    CHECK(arrived_at < 60 * 5);
    run_steps(&g_s, (int)(EM_SEARCH_TIME * 60.0f) + 10);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_PATROL); /* after listening it goes back on patrol */
}

static void test_a_hunter_close_by_notices_you_and_a_far_one_does_not(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 4, 1, EM_PATROL); /* 3 tiles away */
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_CHASE);
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 6, 1, EM_PATROL); /* 5 tiles away */
    run_steps(&g_s, 1);
    CHECK(g_s.hunters[0].state != EM_CHASE);
    CHECK_EQ_INT(g_s.hunters[0].dist, 5);
    CHECK_EQ_INT(g_s.nearest_hunter, 5);
}

static void test_a_noticing_hunter_freezes_before_it_runs(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 4, 1, EM_PATROL); /* 3 tiles away: it notices you */
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_CHASE);
    CHECK(g_s.hunters[0].windup > 0.0f);
    Vec2 frozen_at = g_s.hunters[0].pos;
    run_steps(&g_s, (int)(EM_NOTICE_DELAY * 60.0f) - 6); /* still inside the freeze */
    CHECK_NEAR(g_s.hunters[0].pos.x, frozen_at.x, 0.0001);
    CHECK_EQ_INT(g_s.lives, EM_START_LIVES);
    run_steps(&g_s, 20); /* the freeze is over: it runs at you */
    CHECK(g_s.hunters[0].pos.x < frozen_at.x - 1.0f || g_s.caught_events == 1);
}

static void test_a_chasing_hunter_gives_up_when_you_get_away(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 2, 1, EM_CHASE);
    stand_on(&g_s, 29, 1); /* 27 tiles away, and the hunter is slower than you */
    run_steps(&g_s, 60);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_CHASE); /* it takes a couple of seconds to give up */
    run_steps(&g_s, 60 * 2);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_SEARCH);
    run_steps(&g_s, (int)(EM_SEARCH_TIME * 60.0f) + 10);
    CHECK_EQ_INT(g_s.hunters[0].state, EM_PATROL);
}

static void test_a_chasing_hunter_follows_the_path_and_catches_you(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 4, 1, EM_PATROL);
    run_steps(&g_s, 60 * 4); /* the player stands still */
    CHECK_EQ_INT(g_s.caught_events, 1);
    CHECK_EQ_INT(g_s.lives, EM_START_LIVES - 1);
}

static void test_being_caught_costs_a_life_and_puts_you_back_safely(void) {
    corridor_map(&g_s, 6);
    stand_on(&g_s, 12, 1);
    put_hunter(&g_s, 0, 12, 1, EM_CHASE); /* right on top of the player */
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.lives, 2);
    CHECK_EQ_INT(g_s.caught_events, 1);
    CHECK(g_s.lost_life);
    CHECK_NEAR(g_s.last_caught.x, echo_maze_tile_center(&g_s, 12, 1).x, 0.5);
    CHECK_NEAR(g_s.player.x, echo_maze_tile_center(&g_s, 1, 1).x, 0.01); /* back at the start of the level */
    CHECK_NEAR(g_s.player.y, echo_maze_tile_center(&g_s, 1, 1).y, 0.01);
    CHECK(g_s.invuln > EM_INVULN_TIME - 0.1f);
    CHECK(echo_maze_path_distance(&g_s, 1, 1, g_s.hunters[0].tx, g_s.hunters[0].ty) >=
          14); /* hunters sent away */
    /* during the protection a hunter standing on you does nothing */
    put_hunter(&g_s, 0, 1, 1, EM_PATROL);
    run_steps(&g_s, 60);
    CHECK_EQ_INT(g_s.lives, 2);
    CHECK(g_s.hunters[0].state != EM_CHASE);
    /* once it wears off, the same hunter catches you */
    run_steps(&g_s, 80);
    put_hunter(&g_s, 0, 1, 1, EM_CHASE);
    run_steps(&g_s, 2);
    CHECK_EQ_INT(g_s.lives, 1);
}

static void test_no_lives_left_is_game_over_and_keeps_the_score(void) {
    corridor_map(&g_s, 6);
    g_s.score = 700;
    g_s.lives = 1;
    put_hunter(&g_s, 0, 1, 1, EM_CHASE);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.lives, 0);
    CHECK(g_s.lost && !g_s.won);
    CHECK(echo_maze_is_over(&g_s));
    CHECK_EQ_INT(echo_maze_score(&g_s), 700); /* what you earned still counts */
    float t = g_s.time;
    run_steps(&g_s, 30);
    CHECK_NEAR(g_s.time, t, 0.0001); /* the game is frozen */
}

static void test_footsteps_are_audible_only_when_a_hunter_is_close(void) {
    CHECK(echo_maze_hunter_audible(0));
    CHECK(echo_maze_hunter_audible(EM_AUDIBLE_TILES));
    CHECK(!echo_maze_hunter_audible(EM_AUDIBLE_TILES + 1));
    CHECK(!echo_maze_hunter_audible(-1)); /* no path at all */
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 8, 1, EM_PATROL);
    put_hunter(&g_s, 1, 20, 1, EM_PATROL);
    run_steps(&g_s, 1);
    CHECK(g_s.hunters[0].audible);
    CHECK(!g_s.hunters[1].audible);
    int before = g_s.hunters[0].steps;
    run_steps(&g_s, 60);
    CHECK(g_s.hunters[0].steps >= before + 1); /* a walking hunter makes footsteps */
}

static void test_a_ping_lets_you_see_a_hunter_for_a_moment(void) {
    corridor_map(&g_s, 6);
    put_hunter(&g_s, 0, 9, 1, EM_PATROL); /* in the corridor with you */
    put_hunter(&g_s, 1, 9, 5, EM_PATROL); /* in the other corridor */
    g_s.invuln = 1000.0f;
    press_ping(&g_s);
    run_steps(&g_s, 40);
    CHECK(g_s.hunters[0].blip > 0.0f);
    CHECK(g_s.hunters[0].blip <= EM_BLIP_TIME);
    CHECK_NEAR(g_s.hunters[1].blip, 0.0, 0.0001);
    run_steps(&g_s, 90);
    CHECK_NEAR(g_s.hunters[0].blip, 0.0, 0.0001); /* gone again: it is invisible unless pinged */
}

/* ---------- levels, lives and score ---------- */

static void test_finishing_a_level_scores_and_builds_the_next(void) {
    echo_maze_init(&g_s, 4);
    CHECK_EQ_INT(echo_maze_score(&g_s), 0);
    CHECK_EQ_INT(g_s.level, 1);
    g_s.charges = 5;
    g_s.level_time = 20.0f;
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    int expected = (800 + 120 * 1 - 6 * 20) + 40 * 5 + 300; /* base + charges left + no life lost */
    CHECK_EQ_INT(echo_maze_score(&g_s), expected);
    CHECK_EQ_INT(g_s.last_level_score, expected);
    CHECK_EQ_INT(g_s.last_level_seconds, 20);
    CHECK(g_s.last_level_clean && !g_s.last_level_gained_life);
    CHECK_EQ_INT(g_s.level_events, 1);
    CHECK_EQ_INT(g_s.level, 2);
    CHECK_EQ_INT(g_s.mw, echo_maze_level_def(2).mw);
    CHECK_EQ_INT(g_s.hunter_count, echo_maze_level_def(2).hunters);
    CHECK_EQ_INT(g_s.charges, echo_maze_level_def(2).charges); /* a fresh battery for the new level */
    CHECK_NEAR(g_s.level_time, 0.0, 0.1);
    CHECK(!echo_maze_is_over(&g_s));
}

static void test_level_score_has_a_floor_and_loses_the_clean_bonus(void) {
    echo_maze_init(&g_s, 4);
    g_s.charges = 0;
    g_s.level_time = 5000.0f; /* very slow */
    g_s.lost_life = true;
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(echo_maze_score(&g_s), 100); /* never below 100, no clean bonus */
    CHECK(!g_s.last_level_clean);
    echo_maze_begin_level(&g_s, 2);
    CHECK(!g_s.lost_life); /* a new level starts clean again */
}

static void test_extra_lives_after_levels_3_and_5_up_to_the_cap(void) {
    echo_maze_init(&g_s, 4);
    echo_maze_begin_level(&g_s, 2);
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.level, 3);
    CHECK_EQ_INT(g_s.lives, 3); /* level 2 gives nothing */
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.level, 4);
    CHECK_EQ_INT(g_s.lives, 4); /* level 3 gives a life */
    CHECK(g_s.last_level_gained_life);
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.level, 5);
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.level, 6);
    CHECK_EQ_INT(g_s.lives, 5); /* level 5 gives another, up to the cap */
    echo_maze_begin_level(&g_s, 3);
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK_EQ_INT(g_s.lives, EM_MAX_LIVES); /* already full: no more */
    CHECK(!g_s.last_level_gained_life);
}

static void test_finishing_level_six_wins_with_a_bonus(void) {
    echo_maze_init(&g_s, 9);
    echo_maze_begin_level(&g_s, 6);
    g_s.lives = 2;
    g_s.charges = 3;
    g_s.level_time = 100.0f;
    stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
    run_steps(&g_s, 1);
    CHECK(g_s.won && !g_s.lost);
    CHECK(echo_maze_is_over(&g_s));
    int level_score = (800 + 120 * 6 - 6 * 100) + 40 * 3 + 300;
    CHECK_EQ_INT(echo_maze_score(&g_s),
                 level_score + 1500 + 300 * 2); /* win bonus: 1500 + 300 per life left */
    CHECK_EQ_INT(g_s.level, EM_LEVELS);
    float t = g_s.time;
    run_steps(&g_s, 30);
    CHECK_NEAR(g_s.time, t, 0.0001);
}

/* ---------- robustness ---------- */

static void test_monkey_is_safe_on_every_level(void) {
    for (int level = 1; level <= EM_LEVELS; level++) {
        echo_maze_init(&g_s, 8 + (unsigned)level);
        echo_maze_begin_level(&g_s, level);
        ArcadeMonkey m;
        arcade_monkey_init(&m, 6 + (unsigned)level);
        for (int i = 0; i < 4000 && !echo_maze_is_over(&g_s); i++) {
            ArcadeInput in;
            arcade_monkey_next(&m, &in);
            echo_maze_step(&g_s, &in, ARC_DT);
            int tx, ty;
            echo_maze_tile_of(&g_s, g_s.player, &tx, &ty);
            CHECK(!echo_maze_is_wall(&g_s, tx, ty));
            CHECK(g_s.charges >= 0 && g_s.charges <= EM_MAX_CHARGES);
            CHECK(g_s.lives >= 0 && g_s.lives <= EM_MAX_LIVES);
            for (int h = 0; h < g_s.hunter_count; h++) {
                int hx, hy;
                echo_maze_tile_of(&g_s, g_s.hunters[h].pos, &hx, &hy);
                CHECK(!echo_maze_is_wall(&g_s, hx, hy)); /* hunters never walk into walls */
            }
        }
    }
}

static void test_a_whole_run_with_hunters_stays_finite(void) {
    echo_maze_init(&g_s, 12);
    ArcadeMonkey m;
    arcade_monkey_init(&m, 99);
    for (int i = 0; i < 60 * 600 && !echo_maze_is_over(&g_s); i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        echo_maze_step(&g_s, &in, ARC_DT);
        if (g_s.level_time > 100.0f) { /* the monkey never finds the exit: skip ahead a level now and then */
            stand_on(&g_s, g_s.exit_tx, g_s.exit_ty);
        }
    }
    CHECK(g_s.score >= 0);
    CHECK(g_s.level >= 1 && g_s.level <= EM_LEVELS);
    CHECK(g_s.time > 0.0f);
}

int main(void) {
    RUN(test_every_level_is_a_perfect_maze);
    RUN(test_the_exit_is_the_deepest_tile);
    RUN(test_path_distance);
    RUN(test_same_seed_same_maze_and_run);
    RUN(test_tile_and_pixel_conversions);
    RUN(test_levels_get_harder);
    RUN(test_batteries_and_hunters_are_placed_sensibly);
    RUN(test_player_cannot_enter_walls);
    RUN(test_pushing_a_wall_lights_it_dimly_for_a_moment);
    RUN(test_ping_lights_every_visible_wall_in_a_long_corridor);
    RUN(test_ping_does_not_reach_past_its_range);
    RUN(test_ring_timing_and_map_memory);
    RUN(test_ping_costs_a_charge_and_waits_for_the_cooldown);
    RUN(test_no_ping_without_charges_and_one_trickles_back);
    RUN(test_batteries_give_charges_up_to_the_cap);
    RUN(test_batteries_show_when_pinged_or_close_but_not_through_walls);
    RUN(test_the_exit_shows_when_pinged_or_close);
    RUN(test_sight_lines);
    RUN(test_ping_alerts_only_hunters_that_can_hear_it);
    RUN(test_a_hunter_close_by_notices_you_and_a_far_one_does_not);
    RUN(test_a_noticing_hunter_freezes_before_it_runs);
    RUN(test_a_chasing_hunter_gives_up_when_you_get_away);
    RUN(test_a_chasing_hunter_follows_the_path_and_catches_you);
    RUN(test_being_caught_costs_a_life_and_puts_you_back_safely);
    RUN(test_no_lives_left_is_game_over_and_keeps_the_score);
    RUN(test_footsteps_are_audible_only_when_a_hunter_is_close);
    RUN(test_a_ping_lets_you_see_a_hunter_for_a_moment);
    RUN(test_finishing_a_level_scores_and_builds_the_next);
    RUN(test_level_score_has_a_floor_and_loses_the_clean_bonus);
    RUN(test_extra_lives_after_levels_3_and_5_up_to_the_cap);
    RUN(test_finishing_level_six_wins_with_a_bonus);
    RUN(test_monkey_is_safe_on_every_level);
    RUN(test_a_whole_run_with_hunters_stays_finite);
    return TEST_SUMMARY();
}
