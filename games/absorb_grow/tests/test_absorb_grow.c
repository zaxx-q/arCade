#include <math.h>

#include "absorb_grow_logic.h"
#include "arcade_test.h"

/* ---- helpers (no CHECK in here: the macros only work inside void test functions) ---- */

static ArcadeInput idle(void) {
    ArcadeInput in;
    arcade_input_clear(&in);
    return in;
}

static void run(absorb_grow_State *s, const ArcadeInput *in, int frames) {
    for (int i = 0; i < frames; i++)
        absorb_grow_step(s, in, ARC_DT);
}

/* Park every blob as a harmless motionless drifter, far enough not to matter but inside the recycle range.
 * Call it AFTER setting s->r: the parked size depends on it (so nothing is too small to be seen). */
static void park_all(absorb_grow_State *s) {
    float size = arc_maxf(3.0f, s->r * 0.2f);
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        ag_Blob *b = &s->blobs[i];
        b->kind = AG_DRIFTER;
        b->r = size;
        b->agility = 0.0f;
        b->phase = 0.0f;
        b->vel = b->drift = vec2(0.0f, 0.0f);
        b->pos = vec2_add(s->pos, vec2(0.9f * absorb_grow_view_radius(s->r), 0.0f));
    }
}

/* Puts one blob in slot `slot`, `dx` world units to the right of the player, standing still. */
static ag_Blob *put_blob(absorb_grow_State *s, int slot, int kind, float r, float dx) {
    ag_Blob *b = &s->blobs[slot];
    b->kind = kind;
    b->r = r;
    b->pos = vec2_add(s->pos, vec2(dx, 0.0f));
    b->vel = b->drift = vec2(0.0f, 0.0f);
    b->agility = 0.0f;
    return b;
}

static int count_kind(const absorb_grow_State *s, int kind) {
    int n = 0;
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        n += s->blobs[i].kind == kind ? 1 : 0;
    return n;
}

/* ---- camera maths ---- */

static void test_zoom_speed_and_view_helpers(void) {
    CHECK_NEAR(absorb_grow_zoom(AG_START_R), 1.0, 0.0001); /* 1.0 at the start */
    CHECK_NEAR(absorb_grow_zoom(1.0f), 1.0, 0.0001);       /* never zooms IN below the start size */
    float prev = absorb_grow_zoom(AG_START_R);
    float prev_speed_screen = 1.0e9f;
    for (float r = 20.0f; r < 5000.0f; r *= 1.3f) {
        float z = absorb_grow_zoom(r);
        CHECK(z < prev && z > 0.0f); /* strictly decreasing */
        prev = z;
        CHECK(absorb_grow_view_radius(r) > 0.0f);
        float on_screen = absorb_grow_speed(r) * z; /* the speed you SEE: about the same, slowly lower */
        CHECK(on_screen > 100.0f && on_screen <= 210.5f);
        CHECK(on_screen <= prev_speed_screen + 0.001f);
        prev_speed_screen = on_screen;
    }
    CHECK_NEAR(absorb_grow_view_radius(AG_START_R), 734.0, 0.01);
    /* the player's screen radius grows slowly: about 14 px -> 25 px at 150 -> 40 px at 1000 */
    CHECK_NEAR(150.0f * absorb_grow_zoom(150.0f), 25.0, 1.5);
    CHECK_NEAR(1000.0f * absorb_grow_zoom(1000.0f), 40.0, 2.0);
}

static void test_helpers_stay_finite_at_huge_sizes(void) {
    float r = 3000.0f;
    CHECK(isfinite(absorb_grow_zoom(r)) && absorb_grow_zoom(r) > 0.0f);
    CHECK(isfinite(absorb_grow_view_radius(r)));
    CHECK(isfinite(absorb_grow_speed(r)) && absorb_grow_speed(r) > 0.0f);
    CHECK(absorb_grow_stage_of(r) == AG_STAGES - 1);
}

static void test_stage_table(void) {
    CHECK_EQ_INT(absorb_grow_stage_of(14.0f), 0);
    CHECK_EQ_INT(absorb_grow_stage_of(33.9f), 0);
    CHECK_EQ_INT(absorb_grow_stage_of(34.0f), 1);
    CHECK_EQ_INT(absorb_grow_stage_of(84.9f), 1);
    CHECK_EQ_INT(absorb_grow_stage_of(85.0f), 2);
    CHECK_EQ_INT(absorb_grow_stage_of(210.0f), 3);
    CHECK_EQ_INT(absorb_grow_stage_of(520.0f), 4);
    for (int k = 1; k < AG_STAGES; k++) { /* each threshold about 2.5x the one before */
        float ratio = absorb_grow_stage_radius(k) / (k == 1 ? AG_START_R : absorb_grow_stage_radius(k - 1));
        CHECK(ratio > 2.3f && ratio < 2.6f);
        CHECK_STR_EQ(absorb_grow_stage_name(k) != NULL ? "ok" : "null", "ok");
    }
}

/* ---- the world is made around you ---- */

static void test_init_is_sane_and_sized_relative_to_the_player(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    CHECK_NEAR(s.r, AG_START_R, 0.0001);
    CHECK(!absorb_grow_is_over(&s));
    int crumbs = 0;
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        CHECK(s.blobs[i].r >= AG_MIN_BLOB_R && s.blobs[i].r <= 6.0f * AG_START_R + 0.01f);
        CHECK(vec2_dist(s.blobs[i].pos, s.pos) > s.r * 10.0f); /* nothing starts on top of you */
        crumbs += s.blobs[i].r < 0.4f * s.r ? 1 : 0;
    }
    CHECK(crumbs >= AG_MAX_BLOBS / 5); /* plenty of small snacks for a constant feeding feel */
    CHECK_EQ_INT(count_kind(&s, AG_APEX) + count_kind(&s, AG_MAW), 0); /* no giant before stage 1 */
}

static void test_far_blobs_are_recycled_into_a_ring_outside_the_view(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 4);
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        s.blobs[i].pos = vec2(1.0e6f + 10.0f * (float)i, -1.0e6f); /* all of them left far behind */
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    float view = absorb_grow_view_radius(s.r);
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        float d = vec2_dist(s.blobs[i].pos, s.pos);
        CHECK(d >= view * 1.05f + s.blobs[i].r - 0.5f); /* just outside the view ... */
        CHECK(d <= view * 1.3f + s.blobs[i].r + 0.5f);  /* ... and not far from it */
    }
}

static void test_new_blobs_are_sized_by_the_current_player_size(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 4);
    s.r = 200.0f;
    s.stage = absorb_grow_stage_of(s.r);
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        s.blobs[i].pos = vec2(1.0e6f, 1.0e6f);
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        CHECK(s.blobs[i].r >= 0.08f * 200.0f - 0.01f); /* the world scales with you */
        CHECK(s.blobs[i].r <= 6.0f * 200.0f + 0.01f);
    }
}

/* Counts hunters and spiky blobs among 30 x AG_MAX_BLOBS freshly made blobs of one stage. */
static void count_new_blobs(int stage, int *hunters, int *spikes) {
    absorb_grow_State s;
    absorb_grow_init(&s, 9);
    s.stage = stage;
    *hunters = *spikes = 0;
    ArcadeInput in = idle();
    for (int round = 0; round < 30; round++) {
        for (int i = 0; i < AG_MAX_BLOBS; i++)
            s.blobs[i].pos = vec2(1.0e6f, 1.0e6f); /* far away: every slot is recycled into a new blob */
        absorb_grow_step(&s, &in, ARC_DT);
        *hunters += count_kind(&s, AG_HUNTER);
        *spikes += count_kind(&s, AG_SPIKY);
    }
}

static void test_deeper_stages_make_more_hunters_and_spikes(void) {
    int hunters[AG_STAGES], spikes[AG_STAGES];
    for (int k = 0; k < AG_STAGES; k++)
        count_new_blobs(k, &hunters[k], &spikes[k]);
    CHECK(hunters[0] > 0 && spikes[0] > 0);         /* they exist from the start ... */
    CHECK(hunters[AG_STAGES - 1] > 3 * hunters[0]); /* ... but the deeper you go, the more there are */
    CHECK(spikes[AG_STAGES - 1] > 5 * spikes[0]);
    for (int k = 1; k < AG_STAGES; k++)
        CHECK(hunters[k] >= hunters[k - 1] &&
              spikes[k] >= spikes[k - 1]); /* never fewer than the stage before */
}

static void test_blobs_too_small_to_see_are_recycled(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 4);
    park_all(&s);
    s.blobs[5].r = 0.001f; /* far below one pixel on screen */
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(s.blobs[5].r >= AG_MIN_BLOB_R);
}

static void test_the_population_stays_full_and_finite(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 6);
    ArcadeMonkey m;
    arcade_monkey_init(&m, 3);
    for (int i = 0; i < 4000 && !absorb_grow_is_over(&s); i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        absorb_grow_step(&s, &in, ARC_DT);
    }
    for (int i = 0; i < AG_MAX_BLOBS; i++) { /* every slot always holds a real blob */
        CHECK(isfinite(s.blobs[i].pos.x) && isfinite(s.blobs[i].pos.y));
        CHECK(s.blobs[i].r >= AG_MIN_BLOB_R && s.blobs[i].kind >= AG_DRIFTER && s.blobs[i].kind <= AG_MAW);
    }
}

/* ---- the growth rule (unchanged: areas add up with 70% efficiency) ---- */

static void test_relation_is_the_single_source_of_truth(void) {
    ag_Blob b = {{0, 0}, {0, 0}, {0, 0}, 10.0f, 0.0f, 0.0f, AG_DRIFTER};
    CHECK_EQ_INT(absorb_grow_relation(20.0f, &b), AG_REL_EDIBLE);  /* 2.0x */
    CHECK_EQ_INT(absorb_grow_relation(11.1f, &b), AG_REL_EDIBLE);  /* just over 1.1x */
    CHECK_EQ_INT(absorb_grow_relation(11.0f, &b), AG_REL_SIMILAR); /* exactly 1.1x is not "clearly" bigger */
    CHECK_EQ_INT(absorb_grow_relation(10.0f, &b), AG_REL_SIMILAR); /* same size */
    CHECK_EQ_INT(absorb_grow_relation(10.9f, &b), AG_REL_SIMILAR);
    CHECK_EQ_INT(absorb_grow_relation(8.0f, &b), AG_REL_DANGER);
    b.kind = AG_SPIKY;
    CHECK_EQ_INT(absorb_grow_relation(20.0f, &b), AG_REL_HURTS); /* never edible: it hurts */
    CHECK_EQ_INT(absorb_grow_relation(10.5f, &b), AG_REL_HURTS);
    CHECK_EQ_INT(absorb_grow_relation(100.0f, &b), AG_REL_SIMILAR); /* too small to matter (< 25% of you) */
    CHECK_EQ_INT(absorb_grow_relation(8.0f, &b), AG_REL_DANGER);    /* bigger than you: just a predator */
}

static void test_swallowing_a_small_blob_adds_area_and_points(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    put_blob(&s, 0, AG_DRIFTER, 8.0f, 0.0f);
    float before = s.r;
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.absorbed, 1);
    CHECK_NEAR(s.r, sqrtf(before * before + 0.7f * 8.0f * 8.0f), 0.001);
    CHECK_EQ_INT(s.absorb_events, 1);
    CHECK_NEAR(s.last_absorb_r, 8.0, 0.0001);
    CHECK_EQ_INT(s.points, absorb_grow_swallow_points(8.0f, 1)); /* (10 + 2 r) x chain */
    CHECK_EQ_INT(s.points, 26);
    CHECK(vec2_dist(s.blobs[0].pos, s.pos) >
          absorb_grow_view_radius(s.r)); /* it came back from outside the view */
}

static void test_a_predator_ends_the_game_and_similar_size_is_harmless(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    put_blob(&s, 0, AG_DRIFTER, 60.0f, 0.0f);
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(absorb_grow_is_over(&s));
    CHECK(!s.won);

    absorb_grow_init(&s, 1);
    park_all(&s);
    put_blob(&s, 0, AG_DRIFTER, s.r, 0.0f); /* same size: neither side can swallow the other */
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(!absorb_grow_is_over(&s));
    CHECK_EQ_INT(s.absorbed, 0);
}

static void test_a_blob_must_be_deep_inside_before_it_is_swallowed(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    put_blob(&s, 0, AG_DRIFTER, 6.0f, 13.0f); /* touching the edge: the centre is outside (13 > 14 - 1.8) */
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.absorbed, 0);
    put_blob(&s, 0, AG_DRIFTER, 6.0f, 8.0f); /* centre well inside */
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.absorbed, 1);
}

/* ---- chain ---- */

static void test_chain_multiplies_points_inside_its_window(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ArcadeInput in = idle();
    put_blob(&s, 0, AG_DRIFTER, 3.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.chain, 1);
    run(&s, &in, 30); /* half a second later */
    put_blob(&s, 1, AG_DRIFTER, 3.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.chain, 2);
    CHECK_EQ_INT(s.points, absorb_grow_swallow_points(3.0f, 1) + absorb_grow_swallow_points(3.0f, 2));
    CHECK_EQ_INT(absorb_grow_swallow_points(3.0f, 2), 2 * 16);
    run(&s, &in, 80); /* more than 1.2 s of nothing: the chain is gone */
    CHECK_EQ_INT(s.chain, 0);
    put_blob(&s, 2, AG_DRIFTER, 3.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.chain, 1);
}

static void test_chain_is_capped(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ArcadeInput in = idle();
    for (int i = 0; i < 12; i++) {
        put_blob(&s, i, AG_DRIFTER, 3.0f, 0.0f);
        absorb_grow_step(&s, &in, ARC_DT);
    }
    CHECK_EQ_INT(s.chain, AG_CHAIN_MAX);
}

/* ---- blob kinds ---- */

static void test_prey_flees_inside_its_fear_radius_only(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ag_Blob *b = put_blob(&s, 0, AG_PREY, 6.0f, 100.0f);
    b->agility = 0.6f;
    ArcadeInput in = idle();
    run(&s, &in, 60);
    CHECK(vec2_dist(s.blobs[0].pos, s.pos) > 180.0f); /* it ran away from you */
    CHECK(s.blobs[0].pos.x > 100.0f);

    absorb_grow_init(&s, 1);
    park_all(&s);
    b = put_blob(&s, 0, AG_PREY, 6.0f, 500.0f); /* beyond 0.4 view radii (294): it does not notice you */
    b->agility = 0.6f;
    run(&s, &in, 60);
    CHECK_NEAR(s.blobs[0].pos.x, 500.0, 0.01);
}

static void test_prey_is_slower_than_you_so_a_chase_can_succeed(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ag_Blob *b = put_blob(&s, 0, AG_PREY, 6.0f, 120.0f);
    b->agility = 0.75f; /* the fastest prey there is */
    ArcadeInput in = idle();
    in.move_x = 1.0f; /* chase it */
    int caught = -1;
    for (int i = 0; i < 60 * 15 && caught < 0; i++) {
        absorb_grow_step(&s, &in, ARC_DT);
        if (s.absorbed > 0)
            caught = i;
    }
    CHECK(caught >= 0); /* a straight chase catches even the fastest prey, but not at once */
    CHECK(caught > 60);
}

static void test_hunter_chases_only_while_bigger_and_inside_its_radius(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ag_Blob *b = put_blob(&s, 0, AG_HUNTER, 30.0f, 300.0f); /* inside 0.5 x 734 = 367 */
    b->agility = 0.8f;
    ArcadeInput in = idle();
    run(&s, &in, 60);
    CHECK(s.blobs[0].pos.x < 300.0f - 60.0f); /* it came toward you */
    CHECK(!absorb_grow_is_over(&s));

    absorb_grow_init(&s, 1);
    park_all(&s);
    b = put_blob(&s, 0, AG_HUNTER, 30.0f, 500.0f); /* outside: it does not care */
    b->agility = 0.8f;
    run(&s, &in, 60);
    CHECK_NEAR(s.blobs[0].pos.x, 500.0, 0.01);

    absorb_grow_init(&s, 1);
    park_all(&s);
    b = put_blob(&s, 0, AG_HUNTER, 10.0f, 300.0f); /* smaller than you: not a hunter any more */
    b->agility = 0.8f;
    run(&s, &in, 60);
    CHECK_NEAR(s.blobs[0].pos.x, 300.0, 0.01);
}

static void test_you_can_outrun_a_hunter(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ag_Blob *b = put_blob(&s, 0, AG_HUNTER, 30.0f, 150.0f);
    b->agility = 0.85f; /* the fastest hunter */
    ArcadeInput in = idle();
    in.move_x = -1.0f; /* run away, directly away from it */
    run(&s, &in, 60 * 4);
    CHECK(!absorb_grow_is_over(&s));
    CHECK(vec2_dist(s.blobs[0].pos, s.pos) > 150.0f); /* the gap only grew */
}

static void test_spiky_hurts_once_per_window_and_never_below_the_start_size(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    s.r = 40.0f;
    park_all(&s);
    put_blob(&s, 0, AG_SPIKY, 25.0f, 0.0f);
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.hurt_events, 1);
    CHECK_NEAR(s.r, sqrtf(0.85f * 40.0f * 40.0f), 0.001); /* lost 15% of the area */
    CHECK(s.invuln > 0.9f);
    CHECK_EQ_INT(s.absorbed, 0);                                   /* a spiky blob is never eaten */
    CHECK(vec2_dist(s.pos, s.blobs[0].pos) >= s.r + s.blobs[0].r); /* thrown clear of it */

    s.blobs[0].pos = s.pos; /* touching again at once: harmless inside the window */
    float r_after = s.r;
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.hurt_events, 1);
    CHECK_NEAR(s.r, r_after, 0.0001);

    run(&s, &in, 64); /* the window is over */
    s.blobs[0].pos = s.pos;
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.hurt_events, 2);

    absorb_grow_init(&s, 1); /* the floor */
    s.r = 15.0f;
    park_all(&s);
    put_blob(&s, 0, AG_SPIKY, 10.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.hurt_events, 1);
    CHECK_NEAR(s.r, AG_START_R, 0.0001);
}

static void test_spiky_that_is_too_small_is_harmless_and_one_that_is_bigger_is_a_predator(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    s.r = 100.0f;
    park_all(&s);
    put_blob(&s, 0, AG_SPIKY, 5.0f, 0.0f); /* far smaller than a quarter of you */
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.hurt_events, 0);
    CHECK_EQ_INT(s.absorbed, 0);

    absorb_grow_init(&s, 1);
    s.r = 40.0f;
    park_all(&s);
    put_blob(&s, 0, AG_SPIKY, 70.0f, 0.0f); /* bigger than you: just a predator */
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(absorb_grow_is_over(&s));
    CHECK_EQ_INT(s.hurt_events, 0);
}

/* ---- dash ---- */

static void test_dash_costs_area_has_a_cooldown_and_a_minimum_size(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    s.r = 40.0f;
    park_all(&s);
    ArcadeInput in = idle();
    in.move_x = 1.0f;
    absorb_grow_step(&s, &in, ARC_DT); /* gives the dash a heading */
    in.action_pressed = true;
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.dash_events, 1);
    CHECK_NEAR(s.r, sqrtf(0.97f * 40.0f * 40.0f), 0.001); /* 3% of the area */
    CHECK(s.dash_left > 0.25f);
    CHECK(s.dash_cd > 1.3f);

    float r_after = s.r;
    absorb_grow_step(&s, &in, ARC_DT); /* still on cooldown */
    CHECK_EQ_INT(s.dash_events, 1);
    CHECK_NEAR(s.r, r_after, 0.0001);

    ArcadeInput quiet = idle();
    quiet.move_x = 1.0f;
    run(&s, &quiet, 90); /* 1.5 s: the cooldown is over */
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.dash_events, 2);

    absorb_grow_init(&s, 1); /* too small to afford it */
    park_all(&s);
    in.action_pressed = false;
    absorb_grow_step(&s, &in, ARC_DT);
    in.action_pressed = true;
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.dash_events, 0);
    CHECK_NEAR(s.r, AG_START_R, 0.0001);
    s.r = AG_START_R * 1.15f; /* exactly at the limit: still no */
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.dash_events, 0);
    s.r = AG_START_R * 1.16f;
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(s.dash_events, 1);
}

static void test_dash_is_faster_and_keeps_its_heading(void) {
    absorb_grow_State a, b;
    absorb_grow_init(&a, 2);
    absorb_grow_init(&b, 2);
    a.r = b.r = 40.0f;
    park_all(&a);
    park_all(&b);
    ArcadeInput go = idle();
    go.move_x = 1.0f;
    absorb_grow_step(&a, &go, ARC_DT);
    absorb_grow_step(&b, &go, ARC_DT);
    float ax = a.pos.x, bx = b.pos.x;
    ArcadeInput dash = go;
    dash.action_pressed = true;
    absorb_grow_step(&b, &dash, ARC_DT); /* b dashes ... */
    absorb_grow_step(&a, &go, ARC_DT);
    ArcadeInput release = idle(); /* ... and lets go of the stick: the dash keeps going */
    for (int i = 0; i < 16; i++) {
        absorb_grow_step(&a, &go, ARC_DT);
        absorb_grow_step(&b, &release, ARC_DT);
    }
    float ratio = (b.pos.x - bx) / (a.pos.x - ax);
    CHECK(ratio > 1.5f); /* faster, even though b stopped pushing the stick after one frame */
    CHECK_NEAR(b.pos.y, a.pos.y, 0.001);
}

/* ---- stages and the giants ---- */

/* Like park_all, but the giants (APEX/MAW) are left where they are. */
static void park_normals(absorb_grow_State *s) {
    float size = arc_maxf(3.0f, s->r * 0.2f);
    for (int i = 0; i < AG_MAX_BLOBS; i++) {
        ag_Blob *b = &s->blobs[i];
        if (b->kind == AG_APEX || b->kind == AG_MAW)
            continue;
        b->kind = AG_DRIFTER;
        b->r = size;
        b->agility = 0.0f;
        b->vel = b->drift = vec2(0.0f, 0.0f);
        b->pos = vec2_add(s->pos, vec2(0.9f * absorb_grow_view_radius(s->r), 0.0f));
    }
}

static void test_each_stage_brings_one_apex_and_the_last_brings_the_maw(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 7);
    ArcadeInput in = idle();
    float start_r[AG_STAGES] = {0.0f, 33.9f, 84.9f, 209.9f, 519.9f};
    int last_points = 0;
    for (int k = 1; k < AG_STAGES; k++) {
        s.r = start_r[k];
        park_normals(&s);
        put_blob(&s, 100 + k, AG_DRIFTER, 0.3f * s.r, 0.0f); /* a snack that carries you over the line */
        int apex_before = count_kind(&s, AG_APEX);
        absorb_grow_step(&s, &in, ARC_DT);
        CHECK_EQ_INT(s.stage, k);
        CHECK_EQ_INT(s.stage_events, k);
        CHECK(s.points >= last_points + 500 * k); /* a stage-up bonus of 500 x the stage number */
        last_points = s.points;
        bool last_stage = k == AG_STAGES - 1;
        CHECK_EQ_INT(count_kind(&s, AG_APEX), apex_before + (last_stage ? 0 : 1)); /* exactly one new giant */
        CHECK_EQ_INT(count_kind(&s, AG_MAW), last_stage ? 1 : 0);
        int giants_of_this_stage = 0; /* the new one: sized from YOUR size right now, outside the view */
        for (int i = 0; i < AG_MAX_BLOBS; i++) {
            const ag_Blob *g = &s.blobs[i];
            float factor = last_stage ? 2.2f : 2.6f;
            if (g->kind == (last_stage ? AG_MAW : AG_APEX) && fabsf(g->r - factor * s.r) < 0.01f * s.r &&
                vec2_dist(g->pos, s.pos) > absorb_grow_view_radius(s.r))
                giants_of_this_stage++;
        }
        CHECK_EQ_INT(giants_of_this_stage, 1); /* a giant, not yet eatable, and it shows up OFF screen */
        CHECK(absorb_grow_find(&s, last_stage ? AG_MAW : AG_APEX) != NULL);
    }
    CHECK_EQ_INT(count_kind(&s, AG_APEX), 3); /* stages 1, 2 and 3 each left one behind */
}

static void test_stages_never_go_backwards(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 7);
    ArcadeInput in = idle();
    s.r = 100.0f;
    park_all(&s);
    put_blob(&s, 0, AG_DRIFTER, 10.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    int stage = s.stage;
    CHECK(stage >= 1);
    s.r = AG_START_R * 1.2f; /* a spike or dashes could shrink you ... */
    run(&s, &in, 5);
    CHECK_EQ_INT(s.stage, stage); /* ... but the stage stays */
}

static void test_an_apex_hunts_you_and_runs_from_you_once_you_outgrow_it(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    s.r = 40.0f;
    park_all(&s);
    ag_Blob *a = put_blob(&s, 0, AG_APEX, 105.0f, 700.0f); /* 2.6x: bigger than you */
    a->agility = 0.5f;
    ArcadeInput in = idle();
    run(&s, &in, 60);
    CHECK(s.blobs[0].pos.x < 700.0f - 80.0f); /* lumbering toward you */

    absorb_grow_init(&s, 1);
    s.r = 100.0f;
    park_all(&s);
    a = put_blob(&s, 0, AG_APEX, 60.0f, 300.0f); /* you are bigger now: it flees (slowly) */
    a->agility = 0.5f;
    run(&s, &in, 60);
    CHECK(s.blobs[0].pos.x > 300.0f + 20.0f);
}

static void test_the_maw_is_swallowed_to_win_and_it_never_disappears(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    s.r = 600.0f;
    s.stage = AG_STAGES - 1;
    park_all(&s);
    put_blob(&s, 0, AG_MAW, 500.0f, 0.0f); /* 600 > 1.1 x 500: it is yours */
    s.time_left = 100.0f;
    ArcadeInput in = idle();
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(s.won);
    CHECK(absorb_grow_is_over(&s));
    CHECK(absorb_grow_score(&s) >= 2000 + 100 * 20 - 40);

    absorb_grow_init(&s, 1); /* a Maw left far behind is moved back to the ring, not deleted */
    s.r = 600.0f;
    s.stage = AG_STAGES - 1;
    park_all(&s);
    ag_Blob *m = put_blob(&s, 0, AG_MAW, 1400.0f, 0.0f);
    m->pos = vec2(5.0e6f, 5.0e6f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK_EQ_INT(count_kind(&s, AG_MAW), 1);
    CHECK(vec2_dist(s.blobs[0].pos, s.pos) < absorb_grow_view_radius(s.r) * 1.5f + 1400.0f);

    absorb_grow_init(&s, 1); /* the Maw is bigger than you: it ends the run instead */
    s.r = 400.0f;
    s.stage = AG_STAGES - 1;
    park_all(&s);
    put_blob(&s, 0, AG_MAW, 900.0f, 0.0f);
    absorb_grow_step(&s, &in, ARC_DT);
    CHECK(absorb_grow_is_over(&s));
    CHECK(!s.won);
}

static void test_time_runs_out(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 1);
    park_all(&s);
    ArcadeInput in = idle();
    for (int i = 0; i < (int)(AG_TIME * 60.0f) + 120 && !absorb_grow_is_over(&s); i++)
        absorb_grow_step(&s, &in, ARC_DT);
    CHECK(absorb_grow_is_over(&s));
    CHECK(!s.won);
    CHECK_NEAR(s.time_left, 0.0, 0.0001);
}

/* ---- whole-run safety ---- */

static void test_no_nan_at_a_huge_size(void) {
    absorb_grow_State s;
    absorb_grow_init(&s, 5);
    s.r = 3000.0f;
    s.stage = AG_STAGES - 1;
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        s.blobs[i].pos = vec2(1.0e7f, 1.0e7f); /* the world is rebuilt around a giant you */
    ArcadeMonkey m;
    arcade_monkey_init(&m, 8);
    for (int i = 0; i < 3000 && !absorb_grow_is_over(&s); i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        absorb_grow_step(&s, &in, ARC_DT);
        CHECK(isfinite(s.pos.x) && isfinite(s.pos.y) && isfinite(s.r));
    }
    for (int i = 0; i < AG_MAX_BLOBS; i++)
        CHECK(isfinite(s.blobs[i].pos.x) && isfinite(s.blobs[i].r));
}

static void test_monkey_only_loses_size_to_spikes_and_dashes_and_the_score_never_drops(void) {
    for (unsigned seed = 1; seed <= 4; seed++) {
        absorb_grow_State s;
        absorb_grow_init(&s, seed);
        ArcadeMonkey m;
        arcade_monkey_init(&m, seed + 20);
        int last_points = 0, last_stage = 0;
        for (int i = 0; i < 8000 && !absorb_grow_is_over(&s); i++) {
            ArcadeInput in;
            arcade_monkey_next(&m, &in);
            if (i % 50 == 0)
                in.action_pressed = true; /* the monkey rarely dashes: help it */
            int hurts = s.hurt_events, dashes = s.dash_events;
            float before = s.r;
            absorb_grow_step(&s, &in, ARC_DT);
            if (s.hurt_events == hurts && s.dash_events == dashes)
                CHECK(s.r >= before); /* only spikes and the dash cost can make you smaller */
            CHECK(s.r >= AG_START_R);
            CHECK(absorb_grow_score(&s) >= last_points);
            CHECK(s.stage >= last_stage && s.chain <= AG_CHAIN_MAX);
            CHECK(isfinite(s.pos.x) && isfinite(s.pos.y));
            last_points = absorb_grow_score(&s);
            last_stage = s.stage;
        }
    }
}

static void test_deterministic(void) {
    absorb_grow_State a, b;
    absorb_grow_init(&a, 11);
    absorb_grow_init(&b, 11);
    ArcadeMonkey ma, mb;
    arcade_monkey_init(&ma, 2);
    arcade_monkey_init(&mb, 2);
    for (int i = 0; i < 3000; i++) {
        ArcadeInput ia, ib;
        arcade_monkey_next(&ma, &ia);
        arcade_monkey_next(&mb, &ib);
        absorb_grow_step(&a, &ia, ARC_DT);
        absorb_grow_step(&b, &ib, ARC_DT);
    }
    CHECK_EQ_INT(absorb_grow_score(&a), absorb_grow_score(&b));
    CHECK_EQ_INT(a.absorbed, b.absorbed);
    CHECK_NEAR(a.pos.x, b.pos.x, 0.0001);
}

int main(void) {
    RUN(test_zoom_speed_and_view_helpers);
    RUN(test_helpers_stay_finite_at_huge_sizes);
    RUN(test_stage_table);
    RUN(test_init_is_sane_and_sized_relative_to_the_player);
    RUN(test_far_blobs_are_recycled_into_a_ring_outside_the_view);
    RUN(test_new_blobs_are_sized_by_the_current_player_size);
    RUN(test_deeper_stages_make_more_hunters_and_spikes);
    RUN(test_blobs_too_small_to_see_are_recycled);
    RUN(test_the_population_stays_full_and_finite);
    RUN(test_relation_is_the_single_source_of_truth);
    RUN(test_swallowing_a_small_blob_adds_area_and_points);
    RUN(test_a_predator_ends_the_game_and_similar_size_is_harmless);
    RUN(test_a_blob_must_be_deep_inside_before_it_is_swallowed);
    RUN(test_chain_multiplies_points_inside_its_window);
    RUN(test_chain_is_capped);
    RUN(test_prey_flees_inside_its_fear_radius_only);
    RUN(test_prey_is_slower_than_you_so_a_chase_can_succeed);
    RUN(test_hunter_chases_only_while_bigger_and_inside_its_radius);
    RUN(test_you_can_outrun_a_hunter);
    RUN(test_spiky_hurts_once_per_window_and_never_below_the_start_size);
    RUN(test_spiky_that_is_too_small_is_harmless_and_one_that_is_bigger_is_a_predator);
    RUN(test_dash_costs_area_has_a_cooldown_and_a_minimum_size);
    RUN(test_dash_is_faster_and_keeps_its_heading);
    RUN(test_each_stage_brings_one_apex_and_the_last_brings_the_maw);
    RUN(test_stages_never_go_backwards);
    RUN(test_an_apex_hunts_you_and_runs_from_you_once_you_outgrow_it);
    RUN(test_the_maw_is_swallowed_to_win_and_it_never_disappears);
    RUN(test_time_runs_out);
    RUN(test_no_nan_at_a_huge_size);
    RUN(test_monkey_only_loses_size_to_spikes_and_dashes_and_the_score_never_drops);
    RUN(test_deterministic);
    return TEST_SUMMARY();
}
