/* Quality tiers and the adaptive render scale: the numbers of the web version's quality.ts, the pure helpers
 * the renderer and the HUD share, the adaptive scale's behaviour, and the packs at the densities the tiers
 * use. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "arcade_test.h"
#include "swc_air.h"
#include "swc_beams.h"
#include "swc_city.h"
#include "swc_ground.h"
#include "swc_quality.h"
#include "swc_street.h"

static SwcCity city;
static SwcPackedBeams beams;
static SwcCraftPack craft;
static bool lit[SWC_MAX_SITES];

static void test_the_tiers_hold_the_web_versions_numbers(void) {
    const SwcQuality *lo = swc_quality(SWC_TIER_LOW);
    const SwcQuality *me = swc_quality(SWC_TIER_MEDIUM);
    const SwcQuality *hi = swc_quality(SWC_TIER_HIGH);
    CHECK(strcmp(lo->name, "low") == 0 && strcmp(me->name, "medium") == 0 && strcmp(hi->name, "high") == 0);
    CHECK_NEAR(lo->max_pixel_ratio, 1.0, 0.0);
    CHECK_NEAR(me->max_pixel_ratio, 1.5, 0.0);
    CHECK_NEAR(hi->max_pixel_ratio, 2.0, 0.0);
    CHECK_EQ_INT(lo->msaa, 0);
    CHECK_EQ_INT(me->msaa, 0);
    CHECK_EQ_INT(hi->msaa, 4);
    CHECK_NEAR(lo->reflection_scale, 0.0, 0.0);
    CHECK_NEAR(me->reflection_scale, 0.5, 0.0);
    CHECK_NEAR(hi->reflection_scale, 0.5, 0.0);
    CHECK_NEAR(lo->density, 0.35, 0.0);
    CHECK_NEAR(me->density, 0.6, 0.0);
    CHECK_NEAR(hi->density, 1.0, 0.0);
    CHECK_NEAR(lo->fade_start, 1300.0, 0.0);
    CHECK_NEAR(lo->fade_end, 1800.0, 0.0);
    CHECK_NEAR(me->fade_start, 1900.0, 0.0);
    CHECK_NEAR(me->fade_end, 2400.0, 0.0);
    CHECK_NEAR(hi->fade_start, 2500.0, 0.0);
    CHECK_NEAR(hi->fade_end, 3100.0, 0.0);
    CHECK(!lo->crowds && me->crowds && hi->crowds);
    CHECK(!lo->sun_shafts && !me->sun_shafts && hi->sun_shafts);
    CHECK_NEAR(lo->min_render_scale, 0.5, 0.0);
    CHECK_NEAR(lo->max_render_scale, 0.85, 0.0);
    CHECK_NEAR(me->min_render_scale, 0.6, 0.0);
    CHECK_NEAR(me->max_render_scale, 1.0, 0.0);
    CHECK_NEAR(hi->min_render_scale, 0.7, 0.0);
    CHECK_NEAR(hi->max_render_scale, 1.0, 0.0);
    for (int t = 0; t < SWC_TIER_COUNT; t++)
        CHECK_EQ_INT((int)swc_quality((SwcTier)t)->tier, t);
    CHECK_EQ_INT((int)swc_quality((SwcTier)99)->tier, (int)SWC_TIER_HIGH); /* nonsense is "high" */
    CHECK_EQ_INT((int)swc_quality((SwcTier)-1)->tier, (int)SWC_TIER_HIGH);
}

static void test_the_q_key_cycles_down_and_wraps(void) {
    CHECK_EQ_INT((int)swc_tier_next(SWC_TIER_HIGH), (int)SWC_TIER_MEDIUM);
    CHECK_EQ_INT((int)swc_tier_next(SWC_TIER_MEDIUM), (int)SWC_TIER_LOW);
    CHECK_EQ_INT((int)swc_tier_next(SWC_TIER_LOW), (int)SWC_TIER_HIGH);
    SwcTier t = SWC_TIER_HIGH;
    for (int i = 0; i < 3; i++)
        t = swc_tier_next(t);
    CHECK_EQ_INT((int)t, (int)SWC_TIER_HIGH);
}

static void test_names_and_labels(void) {
    SwcTier t = SWC_TIER_HIGH;
    CHECK(swc_tier_from_name("low", &t) && t == SWC_TIER_LOW);
    CHECK(swc_tier_from_name("Medium", &t) && t == SWC_TIER_MEDIUM);
    CHECK(swc_tier_from_name("HIGH", &t) && t == SWC_TIER_HIGH);
    t = SWC_TIER_MEDIUM;
    CHECK(!swc_tier_from_name("ultra", &t) && t == SWC_TIER_MEDIUM);
    CHECK(!swc_tier_from_name("hig", &t));
    CHECK(!swc_tier_from_name("highest", &t));
    CHECK(!swc_tier_from_name("", &t));
    CHECK(!swc_tier_from_name(NULL, &t));
    CHECK(strcmp(swc_tier_label(SWC_TIER_LOW), "LOW") == 0);
    CHECK(strcmp(swc_tier_label(SWC_TIER_MEDIUM), "MEDIUM") == 0);
    CHECK(strcmp(swc_tier_label(SWC_TIER_HIGH), "HIGH") == 0);
}

static void test_crowds_and_the_street_handover_follow_the_tier(void) {
    CHECK_EQ_INT(swc_quality_crowd_per_face(swc_quality(SWC_TIER_HIGH), SWC_CROWD_PER_FACE), 64);
    CHECK_EQ_INT(swc_quality_crowd_per_face(swc_quality(SWC_TIER_MEDIUM), SWC_CROWD_PER_FACE), 38); /* 38.4 */
    CHECK_EQ_INT(swc_quality_crowd_per_face(swc_quality(SWC_TIER_LOW), SWC_CROWD_PER_FACE), 0);
    /* Math.round: halves go up */
    SwcQuality q = *swc_quality(SWC_TIER_MEDIUM);
    q.density = 0.5;
    CHECK_EQ_INT(swc_quality_crowd_per_face(&q, 5), 3);
    /* real cars never reach the far fade: min(880, fadeStart * 0.8) */
    for (int t = 0; t < SWC_TIER_COUNT; t++)
        CHECK_NEAR(swc_quality_handover_end(swc_quality((SwcTier)t), SWC_STREET_HANDOVER_END),
                   SWC_STREET_HANDOVER_END, 0.0);
    q = *swc_quality(SWC_TIER_LOW);
    q.fade_start = 800.0;
    CHECK_NEAR(swc_quality_handover_end(&q, SWC_STREET_HANDOVER_END), 640.0, 1e-9);
}

static void test_the_scene_size_follows_pixel_ratio_scale_and_tier(void) {
    int w, h;
    const SwcQuality *hi = swc_quality(SWC_TIER_HIGH);
    swc_quality_render_size(hi, 1280, 720, 1280, 720, 1.0, &w, &h);
    CHECK_EQ_INT(w, 1280);
    CHECK_EQ_INT(h, 720);
    swc_quality_render_size(hi, 1920, 1080, 1920, 1080, 1.0, &w, &h);
    CHECK_EQ_INT(w, 1920);
    CHECK_EQ_INT(h, 1080);
    swc_quality_render_size(hi, 1280, 720, 1280, 720, 0.5, &w, &h);
    CHECK_EQ_INT(w, 640);
    CHECK_EQ_INT(h, 360);
    /* a retina screen (2 pixels per point): "high" keeps 2, "medium" caps at 1.5, "low" at 1 */
    swc_quality_render_size(hi, 1280, 720, 2560, 1440, 1.0, &w, &h);
    CHECK_EQ_INT(w, 2560);
    swc_quality_render_size(swc_quality(SWC_TIER_MEDIUM), 1280, 720, 2560, 1440, 1.0, &w, &h);
    CHECK_EQ_INT(w, 1920);
    CHECK_EQ_INT(h, 1080);
    swc_quality_render_size(swc_quality(SWC_TIER_LOW), 1280, 720, 2560, 1440, 1.0, &w, &h);
    CHECK_EQ_INT(w, 1280);
    CHECK_EQ_INT(h, 720);
    swc_quality_render_size(swc_quality(SWC_TIER_LOW), 1280, 720, 2560, 1440, 0.85, &w, &h);
    CHECK_EQ_INT(w, 1088);
    CHECK_EQ_INT(h, 612);
    /* never below one pixel, never a ratio under 1 from a window that reports fewer pixels than points */
    swc_quality_render_size(hi, 1, 1, 1, 1, 0.1, &w, &h);
    CHECK_EQ_INT(w, 1);
    CHECK_EQ_INT(h, 1);
    swc_quality_render_size(hi, 1280, 720, 640, 360, 1.0, &w, &h);
    CHECK_EQ_INT(w, 1280);
}

static void test_the_mirror_is_a_share_of_the_frame_and_low_has_none(void) {
    int mw, mh;
    swc_quality_mirror_size(swc_quality(SWC_TIER_HIGH), 1280, 720, &mw, &mh);
    CHECK_EQ_INT(mw, 640);
    CHECK_EQ_INT(mh, 360);
    swc_quality_mirror_size(swc_quality(SWC_TIER_MEDIUM), 1087, 611, &mw, &mh);
    CHECK_EQ_INT(mw, 543);
    CHECK_EQ_INT(mh, 305);
    swc_quality_mirror_size(swc_quality(SWC_TIER_LOW), 1280, 720, &mw, &mh);
    CHECK_EQ_INT(mw, 0);
    CHECK_EQ_INT(mh, 0);
}

/* ---- the adaptive scale ---- */

static void run(SwcAdaptiveScale *a, double seconds, double frame_ms, int *changes) {
    double dt = 1.0 / 60.0;
    for (double t = 0.0; t < seconds; t += dt)
        if (swc_adaptive_update(a, frame_ms, dt) && changes != NULL)
            (*changes)++;
}

static void test_the_scale_starts_at_the_top_and_ignores_the_first_seconds(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.7, 1.0);
    CHECK_NEAR(a.scale, 1.0, 0.0);
    int changes = 0;
    run(&a, 2.9, 80.0, &changes); /* slow frames during the grace: ignored */
    CHECK_EQ_INT(changes, 0);
    CHECK_NEAR(a.scale, 1.0, 0.0);
    CHECK(!swc_adaptive_update(&a, 0.0, 0.016)); /* nonsense input changes nothing */
    CHECK(!swc_adaptive_update(&a, 16.0, 0.0));
    CHECK(!swc_adaptive_update(&a, -3.0, 0.016));
}

static void test_slow_frames_step_the_scale_down_to_the_floor(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.7, 1.0);
    run(&a, 3.0, 40.0, NULL); /* the grace */
    int changes = 0;
    double last = a.scale;
    for (int i = 0; i < 40; i++) {
        run(&a, 1.0, 40.0, &changes);
        CHECK(a.scale <= last + 1e-12);
        CHECK(a.scale >= 0.7 - 1e-12);
        last = a.scale;
    }
    CHECK_NEAR(a.scale, 0.7, 1e-9);
    CHECK(changes >= 3); /* 1.0 -> 0.9 -> 0.8 -> 0.7 */
    CHECK(changes <= 4);
}

static void test_the_first_step_down_comes_after_a_second_of_slow_frames(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 1.0);
    run(&a, 3.0, 40.0, NULL);
    int changes = 0;
    run(&a, 0.8, 40.0, &changes);
    CHECK_EQ_INT(changes, 0);
    run(&a, 0.5, 40.0, &changes);
    CHECK_EQ_INT(changes, 1);
    CHECK_NEAR(a.scale, 0.9, 1e-12);
}

static void test_calm_frames_never_change_a_scale_that_is_at_the_top(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.7, 1.0);
    int changes = 0;
    run(&a, 120.0, 16.7, &changes);
    CHECK_EQ_INT(changes, 0);
    CHECK_NEAR(a.scale, 1.0, 0.0);
}

/* Slow frames until the scale steps down once; returns the seconds that took. */
static double until_step_down(SwcAdaptiveScale *a, double frame_ms) {
    double dt = 1.0 / 60.0, t = 0.0;
    while (t < 30.0) {
        t += dt;
        if (swc_adaptive_update(a, frame_ms, dt))
            break;
    }
    return t;
}

static void test_a_calm_spell_steps_up_by_half_a_step(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.7, 1.0);
    run(&a, 3.0, 16.0, NULL); /* the grace */
    until_step_down(&a, 40.0);
    CHECK_NEAR(a.scale, 0.9, 1e-12);
    run(&a, 1.5, 16.0, NULL); /* the cooldown, and the frame time settling: nothing happens */
    CHECK_NEAR(a.scale, 0.9, 1e-12);
    double dt = 1.0 / 60.0, calm_s = 0.0;
    bool stepped = false;
    while (calm_s < 20.0 && !stepped) {
        calm_s += dt;
        stepped = swc_adaptive_update(&a, 16.0, dt);
    }
    CHECK(stepped);
    CHECK(calm_s >= 4.0); /* the 6 s wait counts from the end of the cooldown, which ended already */
    CHECK(calm_s <= 6.5);
    CHECK_NEAR(a.scale, 0.95, 1e-9);
}

static void test_a_failed_step_up_makes_the_next_attempt_wait_longer(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 1.0);
    run(&a, 3.0, 40.0, NULL);
    run(&a, 6.0, 40.0, NULL); /* well down */
    CHECK_NEAR(a.retry_after, 6.0, 0.0);
    /* calm until it steps up, then slow again within five seconds: that was a mistake */
    for (int i = 0; i < 4000 && a.since_step_up > 1e20; i++)
        run(&a, 0.1, 16.0, NULL);
    CHECK(a.since_step_up < 1.0);
    run(&a, 3.0, 40.0, NULL);
    CHECK_NEAR(a.retry_after, 12.0, 0.0);
}

static void test_the_wait_between_attempts_is_capped(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 1.0);
    a.age = 10.0; /* past the grace */
    a.scale = 0.9;
    a.over = 0.99;         /* one more slow frame is a second of them */
    a.since_step_up = 1.0; /* it stepped up a second ago: that was a mistake */
    a.retry_after = 200.0;
    CHECK(swc_adaptive_update(&a, 40.0, 0.016));
    CHECK_NEAR(a.retry_after, 240.0, 0.0); /* 400 capped */
    CHECK_NEAR(a.scale, 0.8, 1e-12);
    /* a step down long after the last step up leaves the wait alone */
    a.cooldown = 0.0;
    a.over = 0.99;
    a.since_step_up = 100.0;
    a.retry_after = 12.0;
    CHECK(swc_adaptive_update(&a, 40.0, 0.016));
    CHECK_NEAR(a.retry_after, 12.0, 0.0);
}

static void test_a_new_tier_starts_at_its_best_scale(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.7, 1.0);
    swc_adaptive_set_range(&a, 0.5, 0.85); /* "low" */
    CHECK_NEAR(a.scale, 0.85, 0.0);
    CHECK_NEAR(a.min, 0.5, 0.0);
    CHECK_NEAR(a.max, 0.85, 0.0);
    a.scale = 0.5;                        /* the loop had stepped all the way down ... */
    swc_adaptive_set_range(&a, 0.7, 1.0); /* ... and the player goes back to "high" */
    CHECK_NEAR(a.scale, 1.0, 0.0);
    CHECK_NEAR(a.cooldown, 0.0, 0.0);
    CHECK_NEAR(a.retry_after, 6.0, 0.0);
}

/* ---- the packs at the densities the tiers use (reference numbers dumped from the web version) ---- */

typedef struct TierGolden {
    uint32_t seed;
    double density;
    int lit_count;
    double lit_sum;
    int used[3];
    int sky_count, pillar_count;
    double sky_sum, pillar_sum; /* sum of the origin floats */
    int craft;
    int shape_start[4];
    double craft_sum0;
    double lane_sum;
    double spacing;
} TierGolden;

static const TierGolden GOLDEN[] = {
    {1984u,
     0.35,
     101,
     173780.0,
     {50, 48, 3},
     69,
     48,
     472195.7925567627,
     333938.68829345703,
     3015,
     {0, 1974, 2405, 3015},
     9699924.46988535,
     239357.0,
     80.0},
    {1984u,
     0.6,
     123,
     207023.0,
     {62, 56, 5},
     99,
     56,
     666654.3564758301,
     385606.68829345703,
     5172,
     {0, 3413, 4145, 5172},
     16631764.338114738,
     410088.0,
     80.0},
    {7u,
     0.35,
     96,
     140771.0,
     {46, 47, 3},
     69,
     47,
     500595.40518188477,
     299371.05615234375,
     3008,
     {0, 2003, 2415, 3008},
     9671191.989299297,
     239580.0,
     80.0},
    {7u,
     0.6,
     125,
     184951.0,
     {69, 53, 3},
     96,
     53,
     716938.1006851196,
     335367.05615234375,
     5172,
     {0, 3416, 4146, 5172},
     16611481.499453545,
     411685.0,
     80.0},
};

static double sum_floats(const float *p, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++)
        s += p[i];
    return s;
}

static void test_the_packs_match_the_web_version_at_the_tier_densities(void) {
    for (size_t c = 0; c < sizeof(GOLDEN) / sizeof(GOLDEN[0]); c++) {
        const TierGolden *g = &GOLDEN[c];
        swc_city_build(&city, g->seed);
        uint32_t bs = swc_beam_layer_seed(g->seed);
        swc_choose_emitters(&city, g->density, bs, lit);
        int count = 0;
        double sum = 0.0;
        for (int i = 0; i < city.site_count; i++)
            if (lit[i]) {
                count++;
                sum += (double)(i + 1);
            }
        CHECK_EQ_INT(count, g->lit_count);
        CHECK_NEAR(sum, g->lit_sum, 0.5);
        swc_pack_beams(&city, g->density, bs, &beams);
        for (int k = 0; k < 3; k++)
            CHECK_EQ_INT(beams.sites_used[k], g->used[k]);
        CHECK_EQ_INT(beams.sky.count, g->sky_count);
        CHECK_EQ_INT(beams.pillars.count, g->pillar_count);
        CHECK_NEAR(sum_floats(beams.sky.origin, beams.sky.count * 3), g->sky_sum, fabs(g->sky_sum) * 4e-7);
        CHECK_NEAR(sum_floats(beams.pillars.origin, beams.pillars.count * 3), g->pillar_sum,
                   fabs(g->pillar_sum) * 4e-7);

        swc_air_pack_craft(&city, g->density, swc_air_layer_seed(g->seed), &craft);
        CHECK_EQ_INT(craft.count, g->craft);
        for (int s = 0; s < 4; s++)
            CHECK_EQ_INT(craft.shape_start[s], g->shape_start[s]);
        double s0 = 0.0, lane = 0.0;
        for (int i = 0; i < craft.count; i++) {
            s0 += craft.data[i * SWC_CRAFT_STRIDE];
            lane += craft.lane_of[i];
        }
        CHECK_NEAR(s0, g->craft_sum0, fabs(g->craft_sum0) * 8e-7);
        CHECK_NEAR(lane, g->lane_sum, 0.5);
        CHECK_NEAR(swc_lamp_spacing(g->density), g->spacing, 0.0);
    }
}

static void test_a_lower_tier_never_draws_more_than_a_higher_one(void) {
    swc_city_build(&city, 1984u);
    int craft_at[SWC_TIER_COUNT], lit_at[SWC_TIER_COUNT];
    for (int t = 0; t < SWC_TIER_COUNT; t++) {
        const SwcQuality *q = swc_quality((SwcTier)t);
        swc_air_pack_craft(&city, q->density, swc_air_layer_seed(1984u), &craft);
        craft_at[t] = craft.count;
        swc_choose_emitters(&city, q->density, swc_beam_layer_seed(1984u), lit);
        lit_at[t] = 0;
        for (int i = 0; i < city.site_count; i++)
            lit_at[t] += lit[i] ? 1 : 0;
    }
    CHECK(craft_at[SWC_TIER_LOW] < craft_at[SWC_TIER_MEDIUM] &&
          craft_at[SWC_TIER_MEDIUM] < craft_at[SWC_TIER_HIGH]);
    CHECK(lit_at[SWC_TIER_LOW] < lit_at[SWC_TIER_MEDIUM] && lit_at[SWC_TIER_MEDIUM] < lit_at[SWC_TIER_HIGH]);
}

static void test_a_phone_starts_on_the_lowest_tier(void) {
    CHECK(swc_default_tier(false) == SWC_TIER_HIGH);
    CHECK(swc_default_tier(true) == SWC_TIER_LOW);
    CHECK(swc_quality(swc_default_tier(true))->msaa == 0); /* what makes it lighter: no multisampling... */
    CHECK(swc_quality(swc_default_tier(true))->reflection_scale == 0.0); /* ...no mirror pass... */
    CHECK(!swc_quality(swc_default_tier(true))->crowds);                 /* ...no crowds... */
    CHECK(swc_quality(swc_default_tier(true))->density <
          swc_quality(swc_default_tier(false))->density); /* ...and a thinner traffic */
    CHECK(swc_tier_next(SWC_TIER_LOW) == SWC_TIER_HIGH);  /* V from there goes up: all the way round */
}

/* ---- the start-up check ---- */

/* Runs `seconds` of frames of `ms` each (60 Hz steps of the clock), returns the time the verdict came, or -1.
 */
static double watch_run(SwcStartupWatch *w, double from, double seconds, double ms, bool floor) {
    for (double t = 0.0; t < seconds; t += 1.0 / 60.0)
        if (swc_watch_update(w, ms, 1.0 / 60.0, floor))
            return from + t;
    return -1.0;
}

static void test_the_watch_gives_up_on_a_slow_gpu_once(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(w.open);
    double t = watch_run(&w, 0.0, 30.0, 60.0, true); /* 16 frames a second, scale already at its floor */
    CHECK(t > SWC_WATCH_GRACE + SWC_WATCH_HOLD - 0.1 && t < SWC_WATCH_GRACE + SWC_WATCH_HOLD + 0.5);
    CHECK(!w.open);
    CHECK(watch_run(&w, 0.0, 30.0, 60.0, true) < 0.0); /* one verdict per run */
}

static void test_the_watch_ignores_the_first_seconds(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(watch_run(&w, 0.0, SWC_WATCH_GRACE - 0.1, 200.0, true) < 0.0); /* shader compiles are no verdict */
    CHECK(w.open && w.bad == 0.0);
}

static void test_the_watch_waits_for_the_render_scale_to_reach_its_floor(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(watch_run(&w, 0.0, 40.0, 60.0, false) < 0.0); /* slow, but the scale can still give: not yet */
    CHECK(w.open);
}

static void test_the_watch_needs_the_slowness_to_last(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    watch_run(&w, 0.0, SWC_WATCH_GRACE, 16.0, true);
    CHECK(watch_run(&w, 0.0, SWC_WATCH_HOLD - 0.5, 60.0, true) < 0.0); /* a dip... */
    CHECK(watch_run(&w, 0.0, 3.0, 16.0, true) < 0.0);                  /* ...and calm again... */
    CHECK(watch_run(&w, 0.0, SWC_WATCH_HOLD - 0.5, 60.0, true) < 0.0); /* ...a second dip starts from zero */
    CHECK(w.open);
}

static void test_a_calm_run_is_never_given_up_on(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(watch_run(&w, 0.0, 60.0, 17.0, true) < 0.0);
    CHECK(watch_run(&w, 0.0, 60.0, 30.0, true) < 0.0); /* 33 frames a second is not "badly" */
}

static void test_the_check_ends_with_the_start_up(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(watch_run(&w, 0.0, SWC_WATCH_WINDOW + 1.0, 16.0, true) < 0.0);
    CHECK(!w.open); /* it is over: slow frames now are not for it to judge */
    CHECK(watch_run(&w, 0.0, 30.0, 80.0, true) < 0.0);
}

static void test_the_players_choice_closes_the_check(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    watch_run(&w, 0.0, SWC_WATCH_GRACE + 1.0, 60.0, true); /* on its way to a verdict */
    swc_watch_close(&w);
    CHECK(watch_run(&w, 0.0, 30.0, 80.0, true) < 0.0); /* never fires, whatever the frames do */
}

static void test_a_pause_is_not_slowness(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    watch_run(&w, 0.0, SWC_WATCH_GRACE, 16.0, true);
    for (int i = 0; i < 20; i++) /* the app sits in the background for a while: frames of seconds */
        CHECK(!swc_watch_update(&w, 4000.0, 4.0, true));
    CHECK(w.open && w.age < SWC_WATCH_GRACE + 1.0); /* and does not eat the start-up either */
    CHECK(watch_run(&w, 0.0, 30.0, 16.0, true) < 0.0);
}

static void test_the_watch_survives_bad_numbers(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(!swc_watch_update(&w, 0.0, 0.016, true));
    CHECK(!swc_watch_update(&w, -5.0, 0.016, true));
    CHECK(!swc_watch_update(&w, 16.0, 0.0, true));
    CHECK(!swc_watch_update(&w, 16.0, -1.0, true));
    CHECK(w.open && w.age == 0.0);
}

/* Frames take as long as they take (dt = the frame time, not a 60 Hz step): what the check sees on a phone
 * that crawls. Returns the time of the verdict, or -1. */
static double watch_run_real(SwcStartupWatch *w, double seconds, double ms, bool floor) {
    double t = 0.0;
    while (t < seconds) {
        t += ms / 1000.0;
        if (swc_watch_update(w, ms, ms / 1000.0, floor))
            return t;
    }
    return -1.0;
}

static void test_a_crawl_is_given_up_on_in_seconds_without_waiting_for_the_scale(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    double t = watch_run_real(&w, 60.0, 150.0, false); /* 6 frames a second, the scale has not even moved */
    CHECK(t > 0.0);
    CHECK(t >= SWC_WATCH_GRACE + SWC_WATCH_CRAWL_HOLD - 0.01 &&
          t <= SWC_WATCH_GRACE + SWC_WATCH_CRAWL_HOLD + 0.2);
    CHECK(SWC_WATCH_CRAWL_HOLD < SWC_WATCH_HOLD);
    CHECK(!w.open);
}

static void test_a_slow_run_that_is_not_a_crawl_still_waits_for_the_floor(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(SWC_WATCH_CRAWL_MS > SWC_WATCH_BAD_MS);
    CHECK(watch_run_real(&w, SWC_WATCH_WINDOW - 10.0, SWC_WATCH_CRAWL_MS - 10.0, false) < 0.0);
    CHECK(w.open);
    SwcStartupWatch f;
    swc_watch_init(&f);
    CHECK(watch_run_real(&f, 60.0, SWC_WATCH_CRAWL_MS - 10.0, true) > 0.0); /* at the floor it is a verdict */
}

static void test_frames_of_half_a_second_are_slowness_not_a_pause(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    double t = watch_run_real(&w, 60.0, 700.0, false); /* 1.4 frames a second: every frame is "long" */
    CHECK(t > 0.0 && t < 8.0);
}

static void test_the_pause_limit_is_where_a_pause_starts(void) {
    SwcStartupWatch w;
    swc_watch_init(&w);
    CHECK(watch_run_real(&w, 60.0, SWC_WATCH_STALL_MS - 1.0, true) > 0.0); /* just under: slowness */
    swc_watch_init(&w);
    CHECK(watch_run_real(&w, 600.0, SWC_WATCH_STALL_MS, true) <
          0.0); /* at the limit: a pause, never counted */
    CHECK(w.open && w.age == 0.0);
}

/* A phone whose frame time is k_ms at full scale and falls with the square of the scale (fewer pixels), the
 * adaptive scale of the low tier, the check, all in real time. Returns when the check gave up, or -1. */
static double phone_run(double k_ms, bool urgent, double max_s, double *final_scale) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 0.85);
    swc_adaptive_set_urgent(&a, urgent);
    SwcStartupWatch w;
    swc_watch_init(&w);
    double t = 0.0;
    while (t < max_s) {
        double ms = k_ms * a.scale * a.scale;
        ms = ms < 16.7 ? 16.7 : ms;
        t += ms / 1000.0;
        swc_adaptive_update(&a, ms, ms / 1000.0);
        bool at_floor = a.scale <= 0.5 + 1e-6;
        if (swc_watch_update(&w, ms, ms / 1000.0, at_floor)) {
            *final_scale = a.scale;
            return t;
        }
    }
    *final_scale = a.scale;
    return -1.0;
}

static void test_a_phone_that_cannot_keep_up_falls_back_within_seconds(void) {
    double scale;
    double t = phone_run(190.0, true, 120.0, &scale); /* 47 ms even at the floor: 21 frames a second */
    CHECK(t > 0.0 && t < 10.0);
    CHECK_NEAR(scale, 0.5, 1e-9);              /* it was given the whole scale range first */
    t = phone_run(300.0, true, 120.0, &scale); /* 11 frames a second even at the floor: a crawl, at once */
    CHECK(t > 0.0 && t < SWC_WATCH_GRACE + SWC_WATCH_CRAWL_HOLD + 1.0);
}

static void test_a_phone_that_the_smaller_picture_saves_is_not_given_up_on_while_it_steps_down(void) {
    double scale;
    /* 108 ms at the start, 37 ms at the floor: a crawl for a moment, fine once the scale has stepped down */
    CHECK(phone_run(150.0, true, 120.0, &scale) < 0.0);
    CHECK_NEAR(scale, 0.5, 1e-9);
}

static void test_a_phone_that_keeps_up_with_a_smaller_picture_stays_on_the_gpu(void) {
    double scale;
    CHECK(phone_run(120.0, true, 120.0, &scale) < 0.0); /* 30 ms at the floor: fine */
    CHECK_NEAR(scale, 0.5, 1e-9);
}

static void test_urgent_mode_steps_down_in_a_hurry_and_only_then(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 0.85);
    CHECK(!a.urgent);
    swc_adaptive_set_urgent(&a, true);
    CHECK(a.urgent);
    run(&a, SWC_ADAPTIVE_URGENT_GRACE - 0.1, 80.0, NULL);
    CHECK_NEAR(a.scale, 0.85, 0.0); /* the (shorter) grace is still a grace */
    int changes = 0;
    run(&a, 1.0, 80.0, &changes);
    CHECK(changes == 1 || changes == 2); /* a step after 0.4 s of slow frames, the next after the cooldown */
    CHECK(a.scale < 0.8);
    swc_adaptive_set_urgent(&a, false);
    CHECK(!a.urgent);
}

static void test_a_hitch_is_capped_and_a_crawl_is_not(void) {
    SwcAdaptiveScale a;
    swc_adaptive_init(&a, 0.5, 0.85);
    CHECK(!swc_adaptive_update(&a, 9000.0, 9.0)); /* the app comes back from the background: one frame... */
    CHECK(a.age <= SWC_ADAPTIVE_DT_CAP + 1e-9);   /* ... counts for a tenth of a second, not for nine */
    SwcAdaptiveScale u;
    swc_adaptive_init(&u, 0.5, 0.85);
    swc_adaptive_set_urgent(&u, true);
    swc_adaptive_update(&u, 9000.0, 9.0);
    CHECK(u.age <= SWC_ADAPTIVE_URGENT_DT_CAP + 1e-9);
    swc_adaptive_init(&u, 0.5, 0.85);
    swc_adaptive_set_urgent(&u, true);
    swc_adaptive_update(&u, 200.0, 0.2); /* a frame of a crawling phone counts in full */
    CHECK_NEAR(u.age, 0.2, 1e-9);
    run(&a, 4.0, 16.0, NULL); /* past the grace, calm */
    swc_adaptive_update(&a, 9000.0, 9.0);
    CHECK(a.ema < 100.0); /* the hitch's length is capped in the smoothed frame time too */
}

int main(void) {
    RUN(test_the_tiers_hold_the_web_versions_numbers);
    RUN(test_the_q_key_cycles_down_and_wraps);
    RUN(test_names_and_labels);
    RUN(test_crowds_and_the_street_handover_follow_the_tier);
    RUN(test_the_scene_size_follows_pixel_ratio_scale_and_tier);
    RUN(test_the_mirror_is_a_share_of_the_frame_and_low_has_none);
    RUN(test_the_scale_starts_at_the_top_and_ignores_the_first_seconds);
    RUN(test_slow_frames_step_the_scale_down_to_the_floor);
    RUN(test_the_first_step_down_comes_after_a_second_of_slow_frames);
    RUN(test_calm_frames_never_change_a_scale_that_is_at_the_top);
    RUN(test_a_calm_spell_steps_up_by_half_a_step);
    RUN(test_a_failed_step_up_makes_the_next_attempt_wait_longer);
    RUN(test_the_wait_between_attempts_is_capped);
    RUN(test_a_new_tier_starts_at_its_best_scale);
    RUN(test_the_packs_match_the_web_version_at_the_tier_densities);
    RUN(test_a_lower_tier_never_draws_more_than_a_higher_one);
    RUN(test_a_phone_starts_on_the_lowest_tier);
    RUN(test_the_watch_gives_up_on_a_slow_gpu_once);
    RUN(test_the_watch_ignores_the_first_seconds);
    RUN(test_the_watch_waits_for_the_render_scale_to_reach_its_floor);
    RUN(test_the_watch_needs_the_slowness_to_last);
    RUN(test_a_calm_run_is_never_given_up_on);
    RUN(test_the_check_ends_with_the_start_up);
    RUN(test_the_players_choice_closes_the_check);
    RUN(test_a_pause_is_not_slowness);
    RUN(test_the_watch_survives_bad_numbers);
    RUN(test_a_crawl_is_given_up_on_in_seconds_without_waiting_for_the_scale);
    RUN(test_a_slow_run_that_is_not_a_crawl_still_waits_for_the_floor);
    RUN(test_frames_of_half_a_second_are_slowness_not_a_pause);
    RUN(test_the_pause_limit_is_where_a_pause_starts);
    RUN(test_a_phone_that_cannot_keep_up_falls_back_within_seconds);
    RUN(test_a_phone_that_the_smaller_picture_saves_is_not_given_up_on_while_it_steps_down);
    RUN(test_a_phone_that_keeps_up_with_a_smaller_picture_stays_on_the_gpu);
    RUN(test_urgent_mode_steps_down_in_a_hurry_and_only_then);
    RUN(test_a_hitch_is_capped_and_a_crawl_is_not);
    return TEST_SUMMARY();
}
