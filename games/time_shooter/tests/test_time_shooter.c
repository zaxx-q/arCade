#include "arcade_test.h"
#include "time_shooter_logic.h"

/* ---- helpers (no CHECK in here: the macros only work inside void test functions) ---- */

static ArcadeInput idle(void) {
    ArcadeInput in;
    arcade_input_clear(&in);
    return in;
}

/* "Running in place": the player pushes against the right wall, so time runs (time_scale 1) but the player
 * does not move. A test can then watch the enemies without the player walking out of the picture. */
static ArcadeInput run_in_place(void) {
    ArcadeInput in = idle();
    in.move_x = 1.0f;
    return in;
}

/* A fight with nobody in it: the queue is padded so the wave is "not finished" and nothing spawns by itself.
 */
static void make_fight(time_shooter_State *s) {
    time_shooter_init(s, 1);
    s->wave_state = TS_WAVE_FIGHT;
    s->queue[TS_CHASER] = 99;
    s->spawn_timer = 1.0e9f;
    s->player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360.0f);
}

static ts_Enemy *put_enemy(time_shooter_State *s, int slot, int kind, float x, float y) {
    ts_Enemy *e = &s->enemies[slot];
    e->pos = vec2(x, y);
    e->dir = vec2(1.0f, 0.0f);
    e->kind = kind;
    e->phase = TS_PHASE_WALK;
    e->hp = time_shooter_enemy_hp(kind);
    e->hurt = 0.0f;
    e->timer = 0.0f;
    e->alive = true;
    switch (kind) {
    case TS_DASHER:
        e->speed = 50.0f;
        break;
    case TS_SHOOTER:
        e->speed = 90.0f;
        e->timer = 100.0f;
        break;
    case TS_BRUTE:
        e->speed = 55.0f;
        break;
    default:
        e->speed = 100.0f;
        break;
    }
    return e;
}

static ts_Bullet *put_bullet(time_shooter_State *s, int slot, Vec2 pos, Vec2 vel, bool from_enemy) {
    ts_Bullet *b = &s->bullets[slot];
    b->pos = pos;
    b->vel = vel;
    b->hits_left = 1;
    b->last_hit = -1;
    b->from_enemy = from_enemy;
    b->pierce = false;
    b->alive = true;
    return b;
}

static int count_bullets(const time_shooter_State *s, bool from_enemy) {
    int n = 0;
    for (int i = 0; i < TS_MAX_BULLETS; i++)
        n += (s->bullets[i].alive && s->bullets[i].from_enemy == from_enemy) ? 1 : 0;
    return n;
}

static int count_alive(const time_shooter_State *s) {
    int n = 0;
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        n += s->enemies[i].alive ? 1 : 0;
    return n;
}

static int count_pickups(const time_shooter_State *s) {
    int n = 0;
    for (int i = 0; i < TS_MAX_PICKUPS; i++)
        n += s->pickups[i].alive ? 1 : 0;
    return n;
}

static void run(time_shooter_State *s, const ArcadeInput *in, int frames) {
    for (int i = 0; i < frames; i++)
        time_shooter_step(s, in, ARC_DT);
}

/* ---- smooth time ---- */

static void test_ease_scale_goes_up_fast_and_down_slow(void) {
    float up = TS_IDLE_SCALE, down = 1.0f;
    int up_frames = 0, down_frames = 0;
    while (up < 1.0f && up_frames < 600) {
        up = time_shooter_ease_scale(up, 1.0f, ARC_DT);
        up_frames++;
    }
    while (down > TS_IDLE_SCALE && down_frames < 600) {
        down = time_shooter_ease_scale(down, TS_IDLE_SCALE, ARC_DT);
        down_frames++;
    }
    CHECK(up_frames < 600 && down_frames < 600); /* both land exactly on their limit */
    CHECK(up == 1.0f);
    CHECK(down == TS_IDLE_SCALE);
    CHECK(up_frames < down_frames); /* speeding up is quicker than slowing down */
}

static void test_scale_has_real_values_between_the_limits(void) {
    time_shooter_State s;
    make_fight(&s);
    ArcadeInput in = run_in_place();
    time_shooter_step(&s, &in, ARC_DT); /* a one-frame tap: the world moves a little ("scrubbing") */
    CHECK(s.time_scale > TS_IDLE_SCALE + 0.05f);
    CHECK(s.time_scale < 1.0f);
    float peak = s.time_scale;
    in = idle(); /* let go: the gauge falls gradually, never jumps */
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(s.time_scale < peak);
    CHECK(s.time_scale > TS_IDLE_SCALE);
}

static void test_scale_never_leaves_its_range(void) {
    time_shooter_State s;
    make_fight(&s);
    ArcadeMonkey m;
    arcade_monkey_init(&m, 11);
    for (int i = 0; i < 3000; i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        time_shooter_step(&s, &in, ARC_DT);
        CHECK(s.time_scale >= 0.0f && s.time_scale <= 1.0f);
        if (s.over)
            time_shooter_init(&s, (unsigned)i);
    }
}

/* ---- the hook: frozen when idle, running when moving ---- */

static void test_world_is_frozen_when_idle(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    put_enemy(&s, 0, TS_CHASER, 100, 100);
    Vec2 before = s.enemies[0].pos;
    ArcadeInput in = idle();
    run(&s, &in, 120);
    CHECK(vec2_dist(before, s.enemies[0].pos) < 12.0f); /* 2 s idle: crawls instead of covering ~200 px */
    CHECK(s.time_scale == TS_IDLE_SCALE);
}

static void test_world_runs_when_moving(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    put_enemy(&s, 0, TS_CHASER, 100, 100);
    Vec2 before = s.enemies[0].pos;
    ArcadeInput in = idle();
    in.move_x = 1.0f;
    run(&s, &in, 60);
    CHECK(vec2_dist(before, s.enemies[0].pos) > 60.0f);
    CHECK(s.time_scale == 1.0f);
}

static void test_chaser_walks_straight_at_the_player(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    s.player = vec2(600, 300);
    put_enemy(&s, 0, TS_CHASER, 200, 300);
    ArcadeInput in = run_in_place();
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 300); /* far to the right, same row */
    run(&s, &in, 30);
    CHECK_NEAR(s.enemies[0].pos.y, 300.0, 0.01);
    CHECK_NEAR(s.enemies[0].pos.x, 200.0 + 100.0 * 0.5, 0.5); /* 100 px/s for 0.5 s of world time */
}

/* ---- Stasis ---- */

static void test_stasis_freezes_the_world_even_while_walking(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 360);
    put_enemy(&s, 0, TS_CHASER, 900, 360);
    ArcadeInput in = idle();
    in.action_pressed = true;
    in.move_y = 1.0f;
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.stasis_charges, 0); /* it cost the one charge we start with */
    CHECK_EQ_INT(s.stasis_events, 1);
    Vec2 before = s.enemies[0].pos;
    in = idle();
    in.move_y = -1.0f; /* walking about in frozen time */
    run(&s, &in, 100);
    CHECK(s.enemies[0].pos.x == before.x && s.enemies[0].pos.y == before.y); /* not a pixel */
    CHECK(s.time_scale == 0.0f);
    CHECK(s.stasis_left > 0.0f);
}

static void test_stasis_ends_after_its_duration(void) {
    time_shooter_State s;
    make_fight(&s);
    ArcadeInput in = run_in_place();
    in.action_pressed = true;
    time_shooter_step(&s, &in, ARC_DT);
    in = run_in_place();
    int frames = 1;
    while (s.stasis_left > 0.0f && frames < 1000) {
        time_shooter_step(&s, &in, ARC_DT);
        frames++;
    }
    CHECK(frames >= (int)(TS_STASIS_TIME * 60.0f) - 2 && frames <= (int)(TS_STASIS_TIME * 60.0f) + 2);
    run(&s, &in, 60);
    CHECK(s.time_scale == 1.0f); /* and time runs again */
}

static void test_stasis_needs_a_charge_and_a_fight(void) {
    time_shooter_State s;
    make_fight(&s);
    s.stasis_charges = 0;
    ArcadeInput in = idle();
    in.action_pressed = true;
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(s.stasis_left == 0.0f);
    CHECK_EQ_INT(s.stasis_events, 0);

    time_shooter_init(&s, 1); /* a fresh run starts on the banner: no Stasis (and no charge spent) */
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(s.stasis_left == 0.0f);
    CHECK_EQ_INT(s.stasis_charges, 1);

    make_fight(&s); /* while it runs a second press is ignored */
    s.stasis_charges = 3;
    time_shooter_step(&s, &in, ARC_DT);
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.stasis_charges, 2);
}

static void test_bullets_fired_in_stasis_hang_until_it_ends(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 360);
    ArcadeInput in = idle();
    in.action_pressed = true;
    time_shooter_step(&s, &in, ARC_DT);
    in = idle();
    in.fire_pressed = true;
    in.aim_x = 900;
    in.aim_y = 360;
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(count_bullets(&s, false), 1);
    Vec2 where = s.bullets[0].pos;
    in = idle();
    run(&s, &in, 60);
    CHECK(s.bullets[0].pos.x == where.x); /* it hangs in the air */
    in = idle();
    in.move_y = 1.0f;
    run(&s, &in, 120); /* stasis is over by now and the bullet flies */
    CHECK(!s.bullets[0].alive || s.bullets[0].pos.x > where.x + 100.0f);
}

/* ---- ammo ---- */

static void test_ammo_costs_one_per_shot_and_empty_means_dry(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 360);
    ArcadeInput in = idle();
    in.fire = true;
    in.aim_x = 900;
    in.aim_y = 360;
    int shots = 0;
    for (int i = 0; i < 200; i++) {
        s.ammo_timer = 0.0f; /* no regeneration: count only the shots */
        time_shooter_step(&s, &in, ARC_DT);
        shots = s.shot_events;
    }
    CHECK_EQ_INT(shots, TS_AMMO_MAX);
    CHECK_EQ_INT(s.ammo, 0);
    CHECK(s.dry_events > 0); /* clicking on an empty gun is reported to the front-end */
}

static void test_ammo_regenerates_only_in_world_time(void) {
    time_shooter_State s;
    make_fight(&s);
    s.ammo = 0;
    ArcadeInput in = idle();
    run(&s, &in, 600); /* 10 s standing still: the world crawls, so almost nothing comes back */
    CHECK(s.ammo <= 1);
    in = run_in_place();
    run(&s, &in, 120); /* 2 s of running: 1 ammo per 0.5 world seconds */
    CHECK(s.ammo >= 3);
    run(&s, &in, 600);
    CHECK_EQ_INT(s.ammo, TS_AMMO_MAX); /* and it stops at the maximum */
}

static void test_cooldown_limits_fire_rate(void) {
    time_shooter_State s;
    make_fight(&s);
    ArcadeInput in = idle();
    in.fire = true;
    in.aim_x = 100;
    in.aim_y = 300;
    run(&s, &in, 6);
    CHECK_EQ_INT(count_bullets(&s, false), 1); /* 0.1 s of holding fire = one bullet (cooldown 0.25 s) */
}

static void test_bullet_kills_enemy(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 300);
    put_enemy(&s, 0, TS_CHASER, 600, 300)->speed = 0.0f;
    ArcadeInput in = idle();
    in.fire_pressed = true;
    in.aim_x = 600;
    in.aim_y = 300;
    time_shooter_step(&s, &in, ARC_DT);
    in = idle();
    in.move_y = 1.0f; /* keep moving so time keeps running while the bullet flies */
    for (int i = 0; i < 90 && s.kills == 0; i++)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.kills, 1);
    CHECK(!s.enemies[0].alive);
    CHECK(time_shooter_score(&s) >= 100);
}

/* ---- enemy kinds ---- */

static void test_dasher_locks_its_line_dashes_straight_then_recovers(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360); /* held still by the wall */
    ts_Enemy *e = put_enemy(&s, 0, TS_DASHER, 1000, 360);
    ArcadeInput in = run_in_place();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(e->phase, TS_PHASE_WINDUP); /* 280 px away: inside the trigger distance */
    Vec2 locked = e->dir;
    CHECK(locked.x > 0.99f);

    s.player.y = 600; /* the player sidesteps: the line must NOT follow */
    Vec2 start = e->pos;
    for (int i = 0; i < 20; i++)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK(e->pos.x == start.x && e->pos.y == start.y); /* standing still while it winds up */
    int guard = 0;
    while (e->phase == TS_PHASE_WINDUP && guard++ < 200)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(e->phase, TS_PHASE_DASH);
    Vec2 dash_start = e->pos;
    for (int i = 0; i < 12; i++)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_NEAR(e->pos.y, dash_start.y, 0.01); /* locked direction: straight along x */
    CHECK(e->pos.x - dash_start.x > 100.0f);  /* about 560 px/s */
    guard = 0;
    while (e->phase == TS_PHASE_DASH && guard++ < 200)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(e->phase, TS_PHASE_RECOVER);
    CHECK_NEAR(e->pos.x - dash_start.x, TS_DASH_LENGTH, 12.0); /* the telegraph line is as long as the dash */
    Vec2 rest = e->pos;
    run(&s, &in, 20);
    CHECK(e->pos.x == rest.x && e->pos.y == rest.y); /* recovering: no movement */
    guard = 0;
    while (e->phase == TS_PHASE_RECOVER && guard++ < 200)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(e->phase, TS_PHASE_WALK);
}

static void test_dasher_far_away_just_walks(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360);
    ts_Enemy *e = put_enemy(&s, 0, TS_DASHER, 200, 360);
    ArcadeInput in = run_in_place();
    run(&s, &in, 30);
    CHECK_EQ_INT(e->phase, TS_PHASE_WALK);
    CHECK(e->pos.x > 200.0f && e->pos.x < 240.0f); /* about 50 px/s */
}

static void test_shooter_keeps_its_distance(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    s.player = vec2(640 + 0.0f, 360);
    ts_Enemy *far = put_enemy(&s, 0, TS_SHOOTER, 100, 360);  /* 540 px away: approaches */
    ts_Enemy *near = put_enemy(&s, 1, TS_SHOOTER, 700, 360); /* 60 px away: backs off */
    ArcadeInput in = idle();
    in.move_x = 1.0f; /* keep time running... */
    s.player = vec2(640, 360);
    for (int i = 0; i < 300; i++) {
        in.move_x = (i % 2 == 0) ? 1.0f : -1.0f; /* ... but jitter in place */
        time_shooter_step(&s, &in, ARC_DT);
        far->timer = 100.0f; /* never shoot in this test */
        near->timer = 100.0f;
    }
    float d_far = vec2_dist(far->pos, s.player);
    float d_near = vec2_dist(near->pos, s.player);
    CHECK(d_far > 250.0f && d_far < 350.0f);
    CHECK(d_near > 250.0f && d_near < 350.0f);
}

static void test_shooter_fires_an_aimed_bullet_on_its_timer(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    ArcadeInput in = run_in_place();
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360);
    ts_Enemy *e = put_enemy(&s, 0, TS_SHOOTER, ARC_SCREEN_W - TS_PLAYER_R - 300.0f, 100);
    e->timer = 0.05f;
    run(&s, &in, 10);
    CHECK_EQ_INT(count_bullets(&s, true), 1);
    CHECK(e->timer > 0.5f); /* the timer was refilled with the wave's interval */
    const ts_Bullet *b = &s.bullets[0];
    CHECK_NEAR(vec2_len(b->vel), 240.0, 0.5);
    Vec2 to_player = vec2_norm(vec2_sub(s.player, e->pos));
    CHECK(vec2_dot(vec2_norm(b->vel), to_player) > 0.99f); /* aimed at where the player is */
    /* later waves shoot faster, with a floor */
    CHECK(time_shooter_shot_interval(1) > time_shooter_shot_interval(5));
    CHECK_NEAR(time_shooter_shot_interval(99), 1.1, 0.0001);
}

static void test_brute_takes_three_hits(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 300);
    put_enemy(&s, 0, TS_BRUTE, 600, 300)->speed = 0.0f;
    CHECK_EQ_INT(s.enemies[0].hp, 3);
    for (int shot = 1; shot <= 3; shot++) {
        put_bullet(&s, 0, vec2(600, 300), vec2(0, 0), false);
        ArcadeInput in = run_in_place();
        time_shooter_step(&s, &in, ARC_DT);
        if (shot < 3) {
            CHECK(s.enemies[0].alive);
            CHECK(s.enemies[0].hurt > 0.0f); /* the flash */
            CHECK_EQ_INT(s.brute_hit_events, shot);
            CHECK_EQ_INT(s.kills, 0);
        }
    }
    CHECK(!s.enemies[0].alive);
    CHECK_EQ_INT(s.kills, 1);
    CHECK_EQ_INT(s.last_kill_kind, TS_BRUTE);
    CHECK_EQ_INT(s.last_kill_points, 250);
}

static void test_each_kind_has_its_own_size_and_hp(void) {
    CHECK_NEAR(time_shooter_enemy_radius(TS_CHASER), 12.0, 0.001);
    CHECK_NEAR(time_shooter_enemy_radius(TS_DASHER), 11.0, 0.001);
    CHECK_NEAR(time_shooter_enemy_radius(TS_SHOOTER), 12.0, 0.001);
    CHECK_NEAR(time_shooter_enemy_radius(TS_BRUTE), 22.0, 0.001);
    CHECK_EQ_INT(time_shooter_enemy_hp(TS_CHASER), 1);
    CHECK_EQ_INT(time_shooter_enemy_hp(TS_BRUTE), 3);
}

/* ---- enemy bullets ---- */

static void test_enemy_bullets_follow_world_time(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(100, 600);
    put_bullet(&s, 0, vec2(1000, 200), vec2(-240, 0), true);
    ArcadeInput in = idle();
    run(&s, &in, 60); /* 1 s standing still: the bullet hangs in the air (crawls) */
    CHECK(1000.0f - s.bullets[0].pos.x < 12.0f);
    in = idle();
    in.move_x = -1.0f;
    s.player = vec2(900, 600);
    run(&s, &in, 60); /* 1 s of walking: it covers about 240 px */
    CHECK(1000.0f - s.bullets[0].pos.x > 150.0f);
}

static void test_enemy_bullet_kills_the_player(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 300);
    put_bullet(&s, 0, vec2(300, 300), vec2(0, 0), true);
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(time_shooter_is_over(&s));
}

static void test_player_bullet_cancels_an_enemy_bullet(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(100, 600);
    put_bullet(&s, 0, vec2(500, 300), vec2(0, 0), true);
    put_bullet(&s, 1, vec2(500, 300), vec2(0, 0), false);
    int before = s.points;
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(count_bullets(&s, true), 0);
    CHECK_EQ_INT(count_bullets(&s, false), 0); /* both gone */
    CHECK_EQ_INT(s.points, before + 10);
    CHECK_EQ_INT(s.cancel_events, 1);
}

/* ---- piercing ---- */

static void test_pierce_shot_passes_through_three_enemies(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(100, 360);
    for (int i = 0; i < 4; i++)
        put_enemy(&s, i, TS_CHASER, 300.0f + 80.0f * (float)i, 360)->speed = 0.0f;
    s.pierce_shots = 1;
    ArcadeInput in = idle();
    in.fire_pressed = true;
    in.aim_x = 900;
    in.aim_y = 360;
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.pierce_shots, 0);
    CHECK(s.bullets[0].pierce);
    in = idle();
    in.move_y = 1.0f; /* let time run */
    for (int i = 0; i < 120; i++)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.kills, 3);         /* three in a row ... */
    CHECK_EQ_INT(count_alive(&s), 1); /* ... the fourth survives */
}

static void test_normal_shot_stops_at_the_first_enemy(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(100, 360);
    for (int i = 0; i < 3; i++)
        put_enemy(&s, i, TS_CHASER, 300.0f + 80.0f * (float)i, 360)->speed = 0.0f;
    ArcadeInput in = idle();
    in.fire_pressed = true;
    in.aim_x = 900;
    in.aim_y = 360;
    time_shooter_step(&s, &in, ARC_DT);
    in = idle();
    in.move_y = 1.0f;
    for (int i = 0; i < 120; i++)
        time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.kills, 1);
}

/* ---- shield ---- */

static void test_shield_absorbs_a_hit_with_a_shockwave_and_i_frames(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    s.shield = true;
    put_enemy(&s, 0, TS_CHASER, 650, 360)->speed = 0.0f;  /* touching */
    put_enemy(&s, 1, TS_CHASER, 740, 360)->speed = 0.0f;  /* inside the shockwave */
    put_enemy(&s, 2, TS_BRUTE, 600, 380)->speed = 0.0f;   /* inside, but tough */
    put_enemy(&s, 3, TS_CHASER, 1100, 360)->speed = 0.0f; /* far away */
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(!s.over);
    CHECK(!s.shield);
    CHECK_EQ_INT(s.hit_events, 1);
    CHECK(s.invuln > 0.9f);
    CHECK(!s.enemies[0].alive && !s.enemies[1].alive); /* the shockwave counts as kills */
    CHECK_EQ_INT(s.kills, 2);
    CHECK(s.enemies[2].alive && s.enemies[2].hp == 2);          /* the brute lost 1 hp ... */
    CHECK(vec2_dist(s.enemies[2].pos, s.player) >= TS_SHOCK_R); /* ... and was shoved out of the ring */
    CHECK(s.enemies[3].alive);

    /* i-frames: touching again is harmless for a second ... */
    put_enemy(&s, 0, TS_CHASER, 640, 360)->speed = 0.0f;
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(!s.over);
    /* ... and deadly afterwards (no second shield) */
    run(&s, &in, 70);
    CHECK(s.over);
}

static void test_shield_also_eats_an_enemy_bullet(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 300);
    s.shield = true;
    put_bullet(&s, 0, vec2(300, 300), vec2(0, 0), true);
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(!s.over);
    CHECK(!s.shield);
    CHECK_EQ_INT(count_bullets(&s, true), 0);
}

static void test_touching_an_enemy_ends_the_game(void) {
    time_shooter_State s;
    make_fight(&s);
    put_enemy(&s, 0, TS_CHASER, s.player.x, s.player.y)->speed = 0.0f;
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK(time_shooter_is_over(&s));
    int score = time_shooter_score(&s);
    time_shooter_step(&s, &in, ARC_DT); /* no changes after game over */
    CHECK_EQ_INT(time_shooter_score(&s), score);
}

static void test_walking_into_a_frozen_enemy_is_deadly(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 360);
    put_enemy(&s, 0, TS_CHASER, 330, 360)->speed = 0.0f;
    ArcadeInput in = idle();
    in.action_pressed = true;
    time_shooter_step(&s, &in, ARC_DT); /* Stasis on */
    in = idle();
    in.move_x = 1.0f;
    run(&s, &in, 30);
    CHECK(s.over); /* the player moves in real time, so the frozen enemy is a wall of death */
}

/* ---- pickups ---- */

static void test_pickups_are_collected_and_capped(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(300, 300);
    s.stasis_charges = TS_STASIS_MAX;
    s.pierce_shots = TS_PIERCE_MAX - 2;
    s.pickups[0] = (ts_Pickup){vec2(300, 300), TS_PICKUP_LIFE, TS_PICK_STASIS, true};
    s.pickups[1] = (ts_Pickup){vec2(300, 300), TS_PICKUP_LIFE, TS_PICK_SHIELD, true};
    s.pickups[2] = (ts_Pickup){vec2(300, 300), TS_PICKUP_LIFE, TS_PICK_PIERCE, true};
    s.pickups[3] = (ts_Pickup){vec2(900, 500), TS_PICKUP_LIFE, TS_PICK_STASIS, true}; /* out of reach */
    ArcadeInput in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.stasis_charges, TS_STASIS_MAX); /* capped */
    CHECK(s.shield);
    CHECK_EQ_INT(s.pierce_shots, TS_PIERCE_MAX); /* capped */
    CHECK_EQ_INT(s.pickup_events, 3);
    CHECK_EQ_INT(count_pickups(&s), 1);

    s.stasis_charges = 1;
    s.pickups[0] = (ts_Pickup){vec2(300, 300), TS_PICKUP_LIFE, TS_PICK_STASIS, true};
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.stasis_charges, 2);
}

static void test_pickups_expire_in_world_time(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360);
    s.pickups[0] = (ts_Pickup){vec2(300, 300), TS_PICKUP_LIFE, TS_PICK_SHIELD, true};
    ArcadeInput in = idle();
    run(&s, &in, 600); /* 10 s of standing still: the world barely moved, so it is still there */
    CHECK(s.pickups[0].alive);
    in = run_in_place();
    run(&s, &in, 12 * 60); /* a dozen world seconds of running (the idle seconds counted ~0.4) */
    CHECK(!s.pickups[0].alive);
}

static void test_kills_sometimes_drop_a_pickup(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 700); /* far from every pickup, so none are collected */
    ArcadeInput in = run_in_place();
    for (int i = 0; i < 300; i++) {
        put_enemy(&s, 0, TS_CHASER, 200, 200)->speed = 0.0f;
        put_bullet(&s, 0, vec2(200, 200), vec2(0, 0), false);
        time_shooter_step(&s, &in, ARC_DT);
    }
    CHECK_EQ_INT(s.kills, 300);
    CHECK(count_pickups(&s) >= 1); /* 6% of 300 kills: certain for this seed, and capped at 4 slots */
    CHECK(count_pickups(&s) <= TS_MAX_PICKUPS);
}

/* ---- combo and score ---- */

static void kill_one(time_shooter_State *s, const ArcadeInput *in) {
    put_enemy(s, 0, TS_CHASER, 200, 200)->speed = 0.0f;
    put_bullet(s, 0, vec2(200, 200), vec2(0, 0), false);
    time_shooter_step(s, in, ARC_DT);
}

static void test_combo_multiplier_grows_and_is_capped(void) {
    time_shooter_State s;
    make_fight(&s);
    ArcadeInput in = run_in_place();
    int expect[] = {100, 100, 100, 200, 200, 200, 300, 300, 300, 400, 400, 400, 500, 500, 500, 500};
    for (int k = 0; k < 16; k++) {
        kill_one(&s, &in);
        CHECK_EQ_INT(s.last_kill_points, expect[k]);
    }
    CHECK_EQ_INT(time_shooter_multiplier(&s), 5);
    CHECK_EQ_INT(s.kills, 16);
}

static void test_combo_window_runs_in_world_time(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    ArcadeInput in = run_in_place();
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 360);
    kill_one(&s, &in);
    kill_one(&s, &in);
    CHECK_EQ_INT(s.chain, 2);
    in = idle();
    run(&s, &in, 600); /* 10 s of frozen time: the chain is still alive (only ~0.4 world s passed) */
    CHECK_EQ_INT(s.chain, 2);
    in = run_in_place();
    run(&s, &in, 150); /* 2.5 s of running world time: gone */
    CHECK_EQ_INT(s.chain, 0);
    CHECK_EQ_INT(time_shooter_multiplier(&s), 1);
}

static void test_score_adds_points_bonuses_and_world_seconds(void) {
    time_shooter_State s;
    make_fight(&s);
    CHECK_EQ_INT(time_shooter_score(&s), 0);
    s.points = 1234;
    s.world_time = 7.9f;
    CHECK_EQ_INT(time_shooter_score(&s), 1241);
}

/* ---- waves ---- */

static void test_wave_table_and_scaling(void) {
    ts_Wave w1 = time_shooter_wave_def(1);
    CHECK_EQ_INT(w1.counts[TS_CHASER], 7);
    CHECK_EQ_INT(w1.counts[TS_DASHER] + w1.counts[TS_SHOOTER] + w1.counts[TS_BRUTE],
                 0);                                       /* W1: chasers only */
    CHECK(time_shooter_wave_def(2).counts[TS_DASHER] > 0); /* W2 adds dashers */
    CHECK_EQ_INT(time_shooter_wave_def(2).counts[TS_SHOOTER], 0);
    CHECK(time_shooter_wave_def(3).counts[TS_SHOOTER] > 0); /* W3 adds shooters */
    CHECK_EQ_INT(time_shooter_wave_def(3).counts[TS_BRUTE], 0);
    CHECK(time_shooter_wave_def(4).counts[TS_BRUTE] > 0); /* W4 adds brutes */
    int last = 0, past = 0;
    for (int k = 0; k < TS_KIND_COUNT; k++) {
        last += time_shooter_wave_def(TS_WAVE_ROWS).counts[k];
        past += time_shooter_wave_def(TS_WAVE_ROWS + 5).counts[k];
    }
    CHECK(past > last); /* past the table: the last row again, but bigger */
    CHECK(time_shooter_wave_def(TS_WAVE_ROWS + 5).gap < time_shooter_wave_def(TS_WAVE_ROWS).gap);
    CHECK(time_shooter_wave_def(500).gap >= 0.44f); /* with a floor */
    CHECK_NEAR(time_shooter_wave_speed(1), 1.0, 0.0001);
    CHECK_NEAR(time_shooter_wave_speed(6), 1.2, 0.0001); /* +4% per wave */
}

static void test_wave_flow_banner_fight_clear_intermission_next(void) {
    time_shooter_State s;
    time_shooter_init(&s, 3);
    s.invuln = 1.0e9f; /* we only want to watch the wave machine, not survive it */
    CHECK_EQ_INT(s.wave, 1);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_BANNER);
    CHECK_EQ_INT(s.wave_events, 1);

    ArcadeInput in = idle();
    run(&s, &in, 30); /* half the banner: nothing spawns */
    CHECK_EQ_INT(s.wave_state, TS_WAVE_BANNER);
    CHECK_EQ_INT(count_alive(&s), 0);
    CHECK(s.time_scale > 0.9f); /* the banner is not a frozen moment: time runs normally */
    run(&s, &in, 60);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_FIGHT);
    CHECK_EQ_INT(time_shooter_enemies_left(&s), 7);

    for (int i = 0; i < 2000 && s.queue[TS_CHASER] > 0; i++) { /* let the queue spawn (time must run) */
        in = run_in_place();
        time_shooter_step(&s, &in, ARC_DT);
    }
    CHECK_EQ_INT(s.queue[TS_CHASER], 0);
    CHECK(count_alive(&s) > 0);
    CHECK_EQ_INT(s.clear_events, 0); /* enemies are still alive: not cleared */
    for (int i = 0; i < TS_MAX_ENEMIES; i++)
        s.enemies[i].alive = false;
    int before = s.points;
    in = idle();
    time_shooter_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_INTERMISSION);
    CHECK_EQ_INT(s.clear_events, 1);
    CHECK_EQ_INT(s.last_clear_bonus, 250); /* 250 x wave number */
    CHECK_EQ_INT(s.points, before + 250);
    CHECK_EQ_INT(count_pickups(&s), 1); /* the guaranteed drop */
    CHECK_EQ_INT(s.pickups[0].kind, TS_PICK_STASIS);

    run(&s, &in, 170);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_INTERMISSION); /* about 3 s of breather */
    CHECK(s.time_scale > 0.9f);                       /* time runs normally and nothing spawns */
    CHECK_EQ_INT(count_alive(&s), 0);
    run(&s, &in, 20);
    CHECK_EQ_INT(s.wave, 2);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_BANNER);
    CHECK_EQ_INT(s.wave_events, 2);
    run(&s, &in, 80);
    CHECK_EQ_INT(s.wave_state, TS_WAVE_FIGHT);
    CHECK_EQ_INT(s.queue[TS_DASHER] + count_alive(&s) > 0, 1); /* wave 2 has dashers */
}

static void test_guaranteed_pickups_rotate_through_all_kinds(void) {
    time_shooter_State s;
    make_fight(&s);
    s.queue[TS_CHASER] = 0;
    int seen[TS_PICK_COUNT] = {0, 0, 0};
    ArcadeInput in = idle();
    for (int wave = 0; wave < 3; wave++) {
        for (int i = 0; i < TS_MAX_PICKUPS; i++)
            s.pickups[i].alive = false;
        s.wave_state = TS_WAVE_FIGHT;
        time_shooter_step(&s, &in, ARC_DT); /* nobody left and nothing queued: cleared */
        for (int i = 0; i < TS_MAX_PICKUPS; i++)
            if (s.pickups[i].alive)
                seen[s.pickups[i].kind]++;
    }
    CHECK(seen[TS_PICK_STASIS] == 1 && seen[TS_PICK_SHIELD] == 1 && seen[TS_PICK_PIERCE] == 1);
}

static void test_alive_cap_is_respected(void) {
    time_shooter_State s;
    make_fight(&s);
    s.queue[TS_CHASER] = 99;
    s.spawn_timer = 0.0f;
    s.invuln = 1.0e9f;
    s.player = vec2(640, 360);
    ArcadeInput in = idle();
    in.move_x = 1.0f;
    for (int i = 0; i < 3000; i++) {
        s.player = vec2(640, 360); /* stay put: enemies pile up around the middle */
        time_shooter_step(&s, &in, ARC_DT);
        CHECK(count_alive(&s) <= TS_ALIVE_CAP);
    }
    CHECK_EQ_INT(count_alive(&s), TS_ALIVE_CAP);
}

static void test_spawns_are_on_the_edges(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    s.queue[TS_CHASER] = 99;
    s.spawn_timer = 0.0f;
    s.invuln = 1.0e9f;
    ArcadeInput in = idle();
    in.move_x = 1.0f;
    time_shooter_step(&s, &in, ARC_DT);
    int found = 0;
    for (int i = 0; i < TS_MAX_ENEMIES; i++) {
        if (!s.enemies[i].alive)
            continue;
        found++;
        Vec2 p = s.enemies[i].pos;
        CHECK(p.x <= 1.0f || p.x >= ARC_SCREEN_W - 1.0f || p.y <= TS_TOP_MARGIN + 1.0f ||
              p.y >= ARC_SCREEN_H - 1.0f);
    }
    CHECK_EQ_INT(found, 1);
}

/* ---- crowds ---- */

static void test_overlapping_enemies_slide_apart_in_world_time(void) {
    time_shooter_State s;
    make_fight(&s);
    s.time_scale = 1.0f;
    s.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 700);
    put_enemy(&s, 0, TS_BRUTE, 300, 300)->speed = 0.0f;
    put_enemy(&s, 1, TS_BRUTE, 300, 300)->speed = 0.0f; /* exactly on top of each other */
    ArcadeInput in = run_in_place();
    run(&s, &in, 60);
    CHECK(vec2_dist(s.enemies[0].pos, s.enemies[1].pos) > 2.0f * 22.0f - 1.0f);

    /* frozen: they stay where they are */
    time_shooter_State f;
    make_fight(&f);
    f.player = vec2(ARC_SCREEN_W - TS_PLAYER_R, 700);
    put_enemy(&f, 0, TS_CHASER, 300, 300)->speed = 0.0f;
    put_enemy(&f, 1, TS_CHASER, 305, 300)->speed = 0.0f;
    in = idle();
    in.action_pressed = true;
    time_shooter_step(&f, &in, ARC_DT);
    in = idle();
    run(&f, &in, 60);
    CHECK_NEAR(vec2_dist(f.enemies[0].pos, f.enemies[1].pos), 5.0, 0.0001);
}

/* ---- anti-camping: the spawn clock never fully stops while you stand still ---- */

static void test_spawn_clock_trickles_while_frozen_but_not_in_stasis(void) {
    time_shooter_State s;
    make_fight(&s);
    s.player = vec2(640, 360);
    s.queue[TS_CHASER] = 10;
    s.spawn_timer = 0.0f;
    ArcadeInput in = idle();
    run(&s, &in, 60 * 20); /* 20 s standing perfectly still: a few enemies still arrive (4x slower) */
    int arrived = 10 - s.queue[TS_CHASER];
    CHECK(arrived >= 3 && arrived <= 8);

    time_shooter_State t;
    make_fight(&t);
    t.player = vec2(640, 360);
    t.queue[TS_CHASER] = 10;
    t.spawn_timer = 0.0f;
    in = idle();
    in.action_pressed = true;
    time_shooter_step(&t, &in, ARC_DT); /* Stasis: the clock stops completely */
    int left = t.queue[TS_CHASER];
    in = idle();
    run(&t, &in, 100); /* (2.5 s of Stasis) */
    CHECK_EQ_INT(t.queue[TS_CHASER], left);
}

/* A player who never moves and only shoots the nearest enemy used to live forever. Now the crowd wins. */
static void test_a_camper_who_never_moves_eventually_dies(void) {
    for (unsigned seed = 1; seed <= 3; seed++) {
        time_shooter_State s;
        time_shooter_init(&s, seed);
        int steps = 0;
        while (!s.over && steps < 60 * 60 * 12) { /* up to 12 minutes */
            ArcadeInput in = idle();
            float best = 1.0e9f;
            for (int i = 0; i < TS_MAX_ENEMIES; i++) {
                if (!s.enemies[i].alive || vec2_dist(s.player, s.enemies[i].pos) >= best)
                    continue;
                best = vec2_dist(s.player, s.enemies[i].pos);
                in.aim_x = s.enemies[i].pos.x;
                in.aim_y = s.enemies[i].pos.y;
                in.fire = true;
            }
            time_shooter_step(&s, &in, ARC_DT);
            steps++;
        }
        CHECK(s.over);
    }
}

/* ---- whole-run safety ---- */

static void test_deterministic_and_bounded_with_monkey(void) {
    for (unsigned seed = 1; seed <= 4; seed++) {
        time_shooter_State a, b;
        time_shooter_init(&a, seed);
        time_shooter_init(&b, seed);
        ArcadeMonkey ma, mb;
        arcade_monkey_init(&ma, seed + 3);
        arcade_monkey_init(&mb, seed + 3);
        int last_score = 0;
        for (int i = 0; i < 6000; i++) {
            ArcadeInput ia, ib;
            arcade_monkey_next(&ma, &ia);
            arcade_monkey_next(&mb, &ib);
            time_shooter_step(&a, &ia, ARC_DT);
            time_shooter_step(&b, &ib, ARC_DT);
            CHECK(a.player.x >= 0 && a.player.x <= ARC_SCREEN_W && a.player.y >= 0 &&
                  a.player.y <= ARC_SCREEN_H);
            CHECK(time_shooter_score(&a) >= last_score); /* the score never goes down */
            last_score = time_shooter_score(&a);
            CHECK(a.ammo >= 0 && a.ammo <= TS_AMMO_MAX);
            CHECK(a.stasis_charges >= 0 && a.stasis_charges <= TS_STASIS_MAX);
            CHECK(a.pierce_shots >= 0 && a.pierce_shots <= TS_PIERCE_MAX);
            CHECK(count_alive(&a) <= TS_ALIVE_CAP);
            CHECK(a.time_scale >= 0.0f && a.time_scale <= 1.0f);
            CHECK(a.world_time == a.world_time); /* not NaN */
            for (int e = 0; e < TS_MAX_ENEMIES; e++) {
                if (!a.enemies[e].alive)
                    continue;
                CHECK(isfinite(a.enemies[e].pos.x) && isfinite(a.enemies[e].pos.y));
                CHECK(a.enemies[e].pos.x > -60.0f && a.enemies[e].pos.x < ARC_SCREEN_W + 60.0f);
            }
            if (a.over)
                break;
        }
        CHECK_EQ_INT(time_shooter_score(&a), time_shooter_score(&b));
        CHECK_EQ_INT(a.over, b.over);
        CHECK_EQ_INT(a.kills, b.kills);
    }
}

int main(void) {
    RUN(test_ease_scale_goes_up_fast_and_down_slow);
    RUN(test_scale_has_real_values_between_the_limits);
    RUN(test_scale_never_leaves_its_range);
    RUN(test_world_is_frozen_when_idle);
    RUN(test_world_runs_when_moving);
    RUN(test_chaser_walks_straight_at_the_player);
    RUN(test_stasis_freezes_the_world_even_while_walking);
    RUN(test_stasis_ends_after_its_duration);
    RUN(test_stasis_needs_a_charge_and_a_fight);
    RUN(test_bullets_fired_in_stasis_hang_until_it_ends);
    RUN(test_ammo_costs_one_per_shot_and_empty_means_dry);
    RUN(test_ammo_regenerates_only_in_world_time);
    RUN(test_cooldown_limits_fire_rate);
    RUN(test_bullet_kills_enemy);
    RUN(test_dasher_locks_its_line_dashes_straight_then_recovers);
    RUN(test_dasher_far_away_just_walks);
    RUN(test_shooter_keeps_its_distance);
    RUN(test_shooter_fires_an_aimed_bullet_on_its_timer);
    RUN(test_brute_takes_three_hits);
    RUN(test_each_kind_has_its_own_size_and_hp);
    RUN(test_enemy_bullets_follow_world_time);
    RUN(test_enemy_bullet_kills_the_player);
    RUN(test_player_bullet_cancels_an_enemy_bullet);
    RUN(test_pierce_shot_passes_through_three_enemies);
    RUN(test_normal_shot_stops_at_the_first_enemy);
    RUN(test_shield_absorbs_a_hit_with_a_shockwave_and_i_frames);
    RUN(test_shield_also_eats_an_enemy_bullet);
    RUN(test_touching_an_enemy_ends_the_game);
    RUN(test_walking_into_a_frozen_enemy_is_deadly);
    RUN(test_pickups_are_collected_and_capped);
    RUN(test_pickups_expire_in_world_time);
    RUN(test_kills_sometimes_drop_a_pickup);
    RUN(test_combo_multiplier_grows_and_is_capped);
    RUN(test_combo_window_runs_in_world_time);
    RUN(test_score_adds_points_bonuses_and_world_seconds);
    RUN(test_wave_table_and_scaling);
    RUN(test_wave_flow_banner_fight_clear_intermission_next);
    RUN(test_guaranteed_pickups_rotate_through_all_kinds);
    RUN(test_alive_cap_is_respected);
    RUN(test_spawns_are_on_the_edges);
    RUN(test_overlapping_enemies_slide_apart_in_world_time);
    RUN(test_spawn_clock_trickles_while_frozen_but_not_in_stasis);
    RUN(test_a_camper_who_never_moves_eventually_dies);
    RUN(test_deterministic_and_bounded_with_monkey);
    return TEST_SUMMARY();
}
