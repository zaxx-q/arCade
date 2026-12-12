/* Tests for the arCade adapter around the Gritty Golf engine (input mapping, layout, profiles, scoring).
 * The engine itself is covered by tests/gg/ (registered as `gritty_golf.engine`). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "arcade/assets.h"
#include "arcade/state.h"
#include "arcade_test.h"
#include "audio_stub.h"
#include "gg/bmfont.h"
#include "gritty_golf_logic.h"
#include "solutions.h"

/* ---- helpers --------------------------------------------------------------------------------------- */
static ArcadeInput idle(void) {
    ArcadeInput in;
    arcade_input_clear(&in);
    return in;
}

static ArcadeInput press_action(void) {
    ArcadeInput in = idle();
    in.action_pressed = true;
    return in;
}

static ArcadeInput press_key(char c) {
    ArcadeInput in = idle();
    in.typed = c;
    return in;
}

/* a left click at a position given in 256x256 canvas pixels */
static ArcadeInput click_canvas(float cx, float cy) {
    ArcadeInput in = idle();
    in.aim_x = (float)GG_VIEW_X + cx * (float)GG_VIEW_SCALE;
    in.aim_y = (float)GG_VIEW_Y + cy * (float)GG_VIEW_SCALE;
    in.fire_pressed = true;
    return in;
}

static ArcadeInput click_screen(float x, float y) {
    ArcadeInput in = idle();
    in.aim_x = x;
    in.aim_y = y;
    in.fire_pressed = true;
    return in;
}

static ArcadeInput click_rect_center(gritty_golf_Rect r) {
    return click_canvas(r.x + r.w * 0.5f, r.y + r.h * 0.5f);
}

static void step_input(gritty_golf_State *s, ArcadeInput in) {
    gritty_golf_step(s, &in, ARC_DT);
}

static void step_idle(gritty_golf_State *s, int n) {
    for (int i = 0; i < n; i++)
        step_input(s, idle());
}

/* Plays the recorded winning run of `level` from the first tick after the level was (re)started.
 * Returns true when the flag was reached. */
static bool replay_level(gritty_golf_State *s, int level) {
    const Solution *sol = NULL;
    for (int i = 0; i < SOLUTION_COUNT; i++)
        if (SOLUTIONS[i].level == level)
            sol = &SOLUTIONS[i];
    if (sol == NULL)
        return false;
    int next = 0;
    int limit = sol->presses[sol->npress - 1] + 700;
    for (int t = 0; t < limit; t++) {
        bool press = next < sol->npress && sol->presses[next] == t;
        if (press)
            next++;
        step_input(s, press ? press_action() : idle());
        if (s->game.goal_reached)
            return true;
    }
    return false;
}

/* ---- layout ---------------------------------------------------------------------------------------- */
static void test_canvas_geometry(void) {
    CHECK(GG_VIEW_X >= 0 && GG_VIEW_Y >= 0);
    CHECK(GG_VIEW_X + GG_VIEW_SIZE <= ARC_SCREEN_W);
    CHECK(GG_VIEW_Y + GG_VIEW_SIZE <= ARC_SCREEN_H);
    CHECK_EQ_INT(GG_VIEW_SIZE, 512); /* integer 2x only: 3x (768 px) does not fit in 720 px */

    Vec2 top_left = gritty_golf_to_canvas((float)GG_VIEW_X, (float)GG_VIEW_Y);
    CHECK_NEAR(top_left.x, 0.0, 0.0001);
    CHECK_NEAR(top_left.y, 0.0, 0.0001);
    Vec2 mid =
        gritty_golf_to_canvas((float)(GG_VIEW_X + GG_VIEW_SIZE / 2), (float)(GG_VIEW_Y + GG_VIEW_SIZE / 2));
    CHECK_NEAR(mid.x, 128.0, 0.0001);
    CHECK_NEAR(mid.y, 128.0, 0.0001);

    CHECK(gritty_golf_in_canvas(vec2(0.0f, 0.0f)));
    CHECK(gritty_golf_in_canvas(vec2(255.9f, 255.9f)));
    CHECK(!gritty_golf_in_canvas(vec2(256.0f, 100.0f)));
    CHECK(!gritty_golf_in_canvas(vec2(-0.1f, 100.0f)));
    CHECK(!gritty_golf_in_canvas(vec2(100.0f, 256.0f)));
}

static bool rects_overlap(gritty_golf_Rect a, gritty_golf_Rect b) {
    return arc_rects_overlap(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h);
}

static bool rect_inside(gritty_golf_Rect inner, gritty_golf_Rect outer) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
           inner.y + inner.h <= outer.y + outer.h;
}

static void test_canvas_rects_fit(void) {
    gritty_golf_Rect canvas = {0.0f, 0.0f, (float)VIRTUAL_SIZE, (float)VIRTUAL_SIZE};
    gritty_golf_Rect stage = gritty_golf_rect_stage_button();
    gritty_golf_Rect retry = gritty_golf_rect_retry_button();
    gritty_golf_Rect dialog = gritty_golf_rect_dialog();
    CHECK(rect_inside(stage, canvas));
    CHECK(rect_inside(retry, canvas));
    CHECK(rect_inside(dialog, canvas));
    CHECK(!rects_overlap(stage, retry)); /* two icons side by side: a click picks exactly one */
    CHECK(rect_inside(gritty_golf_rect_close(), dialog));

    for (int i = 0; i < LEVEL_COUNT; i++) {
        gritty_golf_Rect a = gritty_golf_rect_stage_cell(i);
        CHECK(rect_inside(a, dialog));
        CHECK(!rects_overlap(a, gritty_golf_rect_close()));
        for (int j = i + 1; j < LEVEL_COUNT; j++)
            CHECK(!rects_overlap(a, gritty_golf_rect_stage_cell(j)));
    }
}

static void test_panel_buttons_fit(void) {
    gritty_golf_Rect canvas = {(float)GG_VIEW_X, (float)GG_VIEW_Y, (float)GG_VIEW_SIZE, (float)GG_VIEW_SIZE};
    gritty_golf_Rect screen = {0.0f, 0.0f, (float)ARC_SCREEN_W, (float)ARC_SCREEN_H};
    for (int i = 0; i < GG_BTN_COUNT; i++) {
        gritty_golf_Rect b = gritty_golf_rect_panel_button(i);
        CHECK(rect_inside(b, screen));
        CHECK(!rects_overlap(b, canvas)); /* a click on a button must never also shoot the ball */
        CHECK(b.x > canvas.x + canvas.w);
        for (int j = i + 1; j < GG_BTN_COUNT; j++)
            CHECK(!rects_overlap(b, gritty_golf_rect_panel_button(j)));
    }
}

/* ---- init and scoring ------------------------------------------------------------------------------ */
static void test_init_is_sane(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK(s.ready);
    CHECK(!gritty_golf_is_over(&s));
    CHECK_EQ_INT(gritty_golf_score(&s), 0);
    CHECK_EQ_INT(s.game.level_idx, 0);
    CHECK_EQ_INT(s.game.screen, SCREEN_PLAY); /* no splash by default: the hub is the title screen */
    CHECK_EQ_INT(s.state_path[0], 0);         /* in memory only */
    gritty_golf_show_splash(&s);
    CHECK_EQ_INT(s.game.screen, SCREEN_SPLASH);
    gritty_golf_shutdown(&s);
    CHECK(!s.ready);
    gritty_golf_shutdown(&s); /* a second call must be harmless */
}

static void test_score_formula(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    Save_RecordClear(&s.game.save, 0, 3, 10.0f);
    Save_RecordClear(&s.game.save, 1, 2, 5.0f);
    CHECK_EQ_INT(gritty_golf_score(&s), 2000 - 40 * 5 - 2 * 15); /* 1000/level - 40/stroke - 2/second */
    Save_RecordClear(&s.game.save, 2, 200, 10.0f); /* absurdly bad run: clamped at 0, never negative */
    Save_RecordClear(&s.game.save, 3, 200, 10.0f);
    CHECK(gritty_golf_score(&s) >= 0);
    CHECK_EQ_INT(gritty_golf_score(&s), 0);
    gritty_golf_shutdown(&s);
}

/* ---- input mapping --------------------------------------------------------------------------------- */
static void test_action_runs_aim_lock_shoot(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    step_input(&s, press_action());
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_AIMING);
    step_idle(&s, 2);
    step_input(&s, press_action());
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_POWER);
    step_idle(&s, 5);
    step_input(&s, press_action());
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    CHECK_EQ_INT(s.game.player.strokes, 1);
    gritty_golf_shutdown(&s);
}

static void test_held_action_is_not_a_press(void) {
    /* `action` is "held", only `action_pressed` is the edge: holding Space must not advance the cycle */
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    for (int i = 0; i < 30; i++) {
        ArcadeInput in = idle();
        in.action = true;
        in.fire = true;
        step_input(&s, in);
    }
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    CHECK_EQ_INT(s.game.player.strokes, 0);
    gritty_golf_shutdown(&s);
}

static void test_click_on_canvas_is_action_but_panels_are_not(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    step_input(&s, click_screen(1000.0f, 200.0f)); /* right panel, not a button */
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    step_input(&s, click_screen(100.0f, 300.0f)); /* left panel */
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    step_input(&s, click_canvas(128.0f, 100.0f)); /* on the canvas */
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_AIMING);
    gritty_golf_shutdown(&s);
}

static void test_canvas_icons(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    step_input(&s, click_rect_center(gritty_golf_rect_stage_button()));
    CHECK(s.game.stage_select_open);
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING); /* the click opened the dialog, it did not shoot */
    step_input(&s, click_rect_center(gritty_golf_rect_close()));
    CHECK(!s.game.stage_select_open);

    int resets = s.game.level_resets;
    step_input(&s, click_rect_center(gritty_golf_rect_retry_button()));
    CHECK_EQ_INT(s.game.level_resets, resets + 1);
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    gritty_golf_shutdown(&s);
}

static void test_keys(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);

    int resets = s.game.level_resets;
    AudioStub_Reset();
    step_input(&s, press_key('r'));
    CHECK_EQ_INT(s.game.level_resets, resets + 1);
    CHECK_EQ_INT(g_sfx_count[SFX_BALL_OOB], 1); /* the engine's sounds still reach the audio seam */
    step_idle(&s, 10);
    step_input(&s, press_key('R')); /* Shift or Caps Lock must not matter */
    CHECK_EQ_INT(s.game.level_resets, resets + 2);

    step_idle(&s, 10);
    CHECK(!s.game.settings.aim_assist);
    step_input(&s, press_key('p'));
    CHECK(s.game.settings.aim_assist);

    step_idle(&s, 10);
    step_input(&s, press_key('l'));
    CHECK(s.game.stage_select_open);
    step_idle(&s, 10);
    step_input(&s, press_key('l'));
    CHECK(!s.game.stage_select_open);

    step_idle(&s, 10);
    CHECK(!s.mute_toggled);
    step_input(&s, press_key('m'));
    CHECK(s.mute_toggled);
    s.mute_toggled = false;

    step_idle(&s, 10);
    step_input(&s, press_key('x')); /* unmapped keys do nothing (Z, X, C were dropped on purpose) */
    step_input(&s, press_key('z'));
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);

    CHECK(!gritty_golf_is_over(&s));
    step_idle(&s, 10);
    step_input(&s, press_key('f')); /* there is no finish key any more: leaving is Esc, and it saves */
    step_idle(&s, 10);
    step_input(&s, press_key('f'));
    CHECK(!gritty_golf_is_over(&s));
    gritty_golf_shutdown(&s);
}

static void test_typed_key_repeat_is_debounced(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    for (int i = 0; i < 5; i++) /* the OS repeats a held key every frame or two */
        step_input(&s, press_key('p'));
    CHECK(s.game.settings.aim_assist); /* toggled once, not five times */

    step_idle(&s, 3);
    step_input(&s, press_key('p')); /* too soon after the last key: still the same press */
    CHECK(s.game.settings.aim_assist);

    step_idle(&s, 8); /* a real pause: the next key is a new press */
    step_input(&s, press_key('p'));
    CHECK(!s.game.settings.aim_assist);
    gritty_golf_shutdown(&s);
}

static void test_panel_buttons(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    gritty_golf_Rect b = gritty_golf_rect_panel_button(GG_BTN_ASSIST);
    step_input(&s, click_screen(b.x + b.w * 0.5f, b.y + b.h * 0.5f));
    CHECK(s.game.settings.aim_assist);
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);

    b = gritty_golf_rect_panel_button(GG_BTN_STAGES);
    step_input(&s, click_screen(b.x + 5.0f, b.y + 5.0f));
    CHECK(s.game.stage_select_open);
    step_input(&s, click_screen(b.x + 5.0f, b.y + 5.0f)); /* the same button closes it again */
    CHECK(!s.game.stage_select_open);

    int resets = s.game.level_resets;
    b = gritty_golf_rect_panel_button(GG_BTN_RESTART);
    step_input(&s, click_screen(b.x + 5.0f, b.y + 5.0f));
    CHECK_EQ_INT(s.game.level_resets, resets + 1);

    CHECK(!gritty_golf_is_over(&s)); /* no panel button ends the run: the old "finish" one is gone */
    b = gritty_golf_rect_panel_button(GG_BTN_COUNT); /* where it used to be: now a click there is nothing */
    step_input(&s, click_screen(b.x + 5.0f, b.y + 5.0f));
    step_input(&s, click_screen(b.x + 5.0f, b.y + 5.0f));
    CHECK(!gritty_golf_is_over(&s));
    gritty_golf_shutdown(&s);
}

static void test_stage_select_dialog(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    step_input(&s, press_key('l'));
    CHECK(s.game.stage_select_open);

    step_input(&s, press_action()); /* game keys are ignored while the dialog is open */
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);
    step_input(&s, click_canvas(5.0f, 5.0f)); /* a click outside every button does nothing either */
    CHECK(s.game.stage_select_open);
    CHECK_EQ_INT(s.game.player.state, BALL_STATE_MOVING);

    step_input(&s, click_rect_center(gritty_golf_rect_stage_cell(7)));
    CHECK(!s.game.stage_select_open);
    CHECK_EQ_INT(s.game.tr.target, 7);
    step_idle(&s, 70); /* the diamond transition covers the screen (30 ticks), swaps the level, reveals it */
    CHECK_EQ_INT(s.game.level_idx, 7);
    CHECK_EQ_INT(s.game.tr.phase, TR_NONE);

    /* every one of the 25 buttons selects its own level */
    for (int i = 0; i < LEVEL_COUNT; i += 6) {
        step_input(&s, press_key('l'));
        step_idle(&s, 10);
        step_input(&s, click_rect_center(gritty_golf_rect_stage_cell(i)));
        step_idle(&s, 70);
        CHECK_EQ_INT(s.game.level_idx, i);
        step_idle(&s, 10);
    }
    gritty_golf_shutdown(&s);
}

/* ---- playing through the adapter ------------------------------------------------------------------- */
static void test_replay_of_level_zero_scores(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK(replay_level(&s, 0));
    CHECK(Save_IsCleared(&s.game.save, 0));
    CHECK_EQ_INT(s.game.save.best_strokes[0], 1);
    int score = gritty_golf_score(&s);
    CHECK(score > 900 && score <= 960); /* 1000 - 40 - 2 * (about 1.5 s) */
    CHECK(!gritty_golf_is_over(&s));    /* clearing a level is not the end of the run */
    gritty_golf_shutdown(&s);
}

static void test_full_campaign_ends_with_the_action_button(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    for (int lvl = 0; lvl < LEVEL_COUNT; lvl++) {
        CHECK_EQ_INT(s.game.level_idx, lvl);
        CHECK(replay_level(&s, lvl));
        for (int t = 0; t < 400 && s.game.tr.phase != TR_NONE; t++)
            step_idle(&s, 1);
        CHECK_EQ_INT(s.game.tr.phase, TR_NONE);
        if (lvl + 1 < LEVEL_COUNT)
            Game_ResetLevel(&s.game, false); /* the next recorded run starts from the exact initial state */
    }
    CHECK_EQ_INT(s.game.screen, SCREEN_ENDING);
    CHECK_EQ_INT(Save_CountCleared(&s.game.save), LEVEL_COUNT);
    CHECK(gritty_golf_score(&s) > 15000);

    step_idle(&s, 30);
    CHECK(!gritty_golf_is_over(&s)); /* the ending screen waits for the player */
    step_input(&s, press_action());
    CHECK(gritty_golf_is_over(&s)); /* ... and "play again" became "finish" */
    CHECK_EQ_INT(s.game.screen, SCREEN_ENDING);
    CHECK_EQ_INT(s.game.tr.phase, TR_NONE); /* the engine did not start a new campaign */

    int frames = s.frames, score = gritty_golf_score(&s);
    step_idle(&s, 20); /* after the end, steps are no-ops */
    CHECK_EQ_INT(s.frames, frames);
    CHECK_EQ_INT(gritty_golf_score(&s), score);
    gritty_golf_shutdown(&s);
}

/* ---- profiles -------------------------------------------------------------------------------------- */
#define STATE "./state.txt" /* the data dir of these tests is "." (the folder the test runs in) */
#define OWNER "gritty_golf"

static bool file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    fclose(f);
    return true;
}

static void clean_up(void) {
    remove(STATE);
    remove(STATE ".tmp");
    remove("./gritty_save_gg_adapter_test.dat");
    remove("./gritty_save_gg_adapter_test.dat.bad");
    remove("./gritty_save_gg_adapter_test.dat.sent");
}

/* How many lines of the game the state file has. */
static int profile_lines(void) {
    return arc_state_scan(STATE, OWNER, NULL, NULL);
}

/* What the player earns by playing: level 0 by the recorded winning run. */
static void earn_level_zero(gritty_golf_State *s) {
    CHECK(replay_level(s, 0));
}

/* A profile in one step, without playing: something is cleared and the next step saves it (white box: the
 * test writes into the engine's save data, the adapter notices the difference like after a real clear). */
static void earn_directly(gritty_golf_State *s, int level) {
    Save_RecordClear(&s->game.save, level, 3, 10.0f);
    step_idle(s, 1);
}

/* The text of a profile line as the adapter writes it, made by hand (two hex digits per byte). */
static void make_line(char *out, size_t size, const char *key, int sent, SaveData save, bool good_checksum) {
    static const char digit[] = "0123456789abcdef";
    if (good_checksum)
        save.checksum = Save_Checksum(&save);
    const unsigned char *b = (const unsigned char *)&save;
    size_t n = (size_t)snprintf(out, size, "%s|%d|", key, sent);
    for (size_t i = 0; i < sizeof(save) && n + 3 < size; i++) {
        out[n++] = digit[b[i] >> 4];
        out[n++] = digit[b[i] & 15];
    }
    out[n] = '\0';
}

static void test_profile_roundtrip(void) {
    clean_up();

    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_NOT_FOUND);
    CHECK_STR_EQ(s.state_path, STATE);
    CHECK_STR_EQ(s.profile_key, "gg_adapter_test");
    CHECK_STR_EQ(s.game.save.name, "GG Adapter Test");
    CHECK_EQ_INT(s.game.level_idx, 0);
    CHECK_EQ_INT(profile_lines(), -1); /* a new player makes no file by only looking */
    earn_level_zero(&s);
    int score = gritty_golf_score(&s);
    CHECK(score > 0);
    CHECK_EQ_INT(profile_lines(), 1); /* saved the moment the level was cleared */
    gritty_golf_shutdown(&s);
    CHECK(!file_exists("./gritty_save_gg_adapter_test.dat")); /* no file of its own any more */

    gritty_golf_State again;
    gritty_golf_init(&again, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "gg adapter test", "./"),
                 SAVE_OK); /* case and trailing slash */
    CHECK_STR_EQ(again.state_path, STATE);
    CHECK_EQ_INT(gritty_golf_score(&again), score);
    CHECK_EQ_INT(again.game.level_idx, 1); /* continues at the first level not yet cleared */
    gritty_golf_shutdown(&again);
    CHECK_EQ_INT(profile_lines(), 1); /* still one line: the same player */
    clean_up();
}

static void test_profiles_share_the_file_with_everyone_else(void) {
    clean_up();
    CHECK(arc_state_set(STATE, "online", "enabled|1"));
    CHECK(arc_state_set(STATE, "beat_dodge", "slide|1"));
    CHECK(arc_state_set(STATE, OWNER, "future|a line of a newer build, not understood here"));

    gritty_golf_State a, b;
    gritty_golf_init(&a, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&a, "Andi Putra", "."), SAVE_NOT_FOUND);
    earn_directly(&a, 0);
    gritty_golf_shutdown(&a);
    gritty_golf_init(&b, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&b, "Budi", "."), SAVE_NOT_FOUND);
    earn_directly(&b, 0);
    earn_directly(&b, 1);
    gritty_golf_shutdown(&b);
    CHECK_EQ_INT(profile_lines(), 3); /* the line of the newer build, Andi and Budi */

    /* each player has a profile of their own; spelling and punctuation do not make another one */
    gritty_golf_State again;
    gritty_golf_init(&again, 3);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "ANDI-PUTRA", "."), SAVE_OK);
    CHECK_EQ_INT(Save_CountCleared(&again.game.save), 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "budi", "."), SAVE_OK);
    CHECK_EQ_INT(Save_CountCleared(&again.game.save), 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "Citra", "."), SAVE_NOT_FOUND);
    CHECK_EQ_INT(Save_CountCleared(&again.game.save), 0);
    earn_directly(&again, 4);
    gritty_golf_shutdown(&again);
    CHECK_EQ_INT(profile_lines(), 4);

    /* whoever else keeps something there is untouched, and the unknown line of the game too */
    char text[ARC_STATE_LINE_MAX + 1];
    CHECK(arc_state_get(STATE, "online", text, sizeof(text)));
    CHECK_STR_EQ(text, "enabled|1");
    CHECK(arc_state_get(STATE, "beat_dodge", text, sizeof(text)));
    CHECK_STR_EQ(text, "slide|1");
    CHECK(arc_state_get(STATE, OWNER, text, sizeof(text))); /* the first line stayed first */
    CHECK_STR_EQ(text, "future|a line of a newer build, not understood here");
    clean_up();
}

/* A level that is already cleared is saved again when its record gets better: fewer strokes, or the same
 * strokes in less time. A worse run changes nothing. */
static void test_a_better_record_is_saved(void) {
    clean_up();
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_NOT_FOUND);
    Save_RecordClear(&s.game.save, 0, 4, 10.0f);
    step_idle(&s, 1);

    Save_RecordClear(&s.game.save, 0, 3, 10.0f); /* fewer strokes, the very same time */
    step_idle(&s, 1);
    gritty_golf_State a;
    gritty_golf_init(&a, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&a, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(a.game.save.best_strokes[0], 3);
    CHECK_NEAR(a.game.save.best_time[0], 10.0f, 0.001f);
    gritty_golf_shutdown(&a);

    Save_RecordClear(&s.game.save, 0, 3, 8.5f); /* the same strokes, faster */
    step_idle(&s, 1);
    gritty_golf_State b;
    gritty_golf_init(&b, 3);
    CHECK_EQ_INT(gritty_golf_open_profile(&b, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(b.game.save.best_strokes[0], 3);
    CHECK_NEAR(b.game.save.best_time[0], 8.5f, 0.001f);
    gritty_golf_shutdown(&b);
    gritty_golf_shutdown(&s);
    clean_up();
}

static void test_the_time_played_is_saved_when_the_game_closes(void) {
    clean_up();
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_NOT_FOUND);
    step_idle(&s, 150); /* a little over two seconds of play, nothing cleared */
    CHECK(s.game.save.play_seconds > 0);
    CHECK_EQ_INT(profile_lines(), -1); /* the seconds alone are not worth a write every second */
    gritty_golf_shutdown(&s);
    CHECK_EQ_INT(profile_lines(), 1); /* ... but they are not lost either */

    gritty_golf_State again;
    gritty_golf_init(&again, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "GG Adapter Test", "."), SAVE_OK);
    CHECK(again.game.save.play_seconds > 0);
    gritty_golf_shutdown(&again);
    clean_up();
}

static void test_only_the_oldest_player_is_forgotten_when_the_file_is_full(void) {
    clean_up();
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    char name[16];
    for (int i = 0; i < 64; i++) {
        snprintf(name, sizeof(name), "player %d", i);
        gritty_golf_open_profile(&s, name, ".");
        earn_directly(&s, 0);
    }
    CHECK_EQ_INT(profile_lines(), 64);

    /* a known player changing does not push anybody out */
    gritty_golf_open_profile(&s, "player 30", ".");
    earn_directly(&s, 1);
    CHECK_EQ_INT(profile_lines(), 64);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "player 0", "."), SAVE_OK);

    /* a 65th player does: the first one in the file goes, everybody else stays */
    gritty_golf_open_profile(&s, "newcomer", ".");
    earn_directly(&s, 0);
    CHECK_EQ_INT(profile_lines(), 64);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "player 0", "."), SAVE_NOT_FOUND);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "player 1", "."), SAVE_OK);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "player 30", "."), SAVE_OK);
    CHECK_EQ_INT(Save_CountCleared(&s.game.save), 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "newcomer", "."), SAVE_OK);
    gritty_golf_shutdown(&s);
    clean_up();
}

/* A line that was edited, cut or made by something else is never used: the player starts fresh and the
 * next save of that player replaces the line. */
static void test_a_damaged_line_is_never_used(void) {
    clean_up();
    SaveData good;
    Save_Init(&good, "GG Adapter Test");
    Save_RecordClear(&good, 0, 2, 5.0f);
    Save_RecordClear(&good, 1, 3, 9.0f);
    char line[ARC_STATE_LINE_MAX + 1];

    make_line(line, sizeof(line), "gg_adapter_test", 0, good, true);
    CHECK(arc_state_set(STATE, OWNER, line));
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK); /* the control: it is fine */
    CHECK_EQ_INT(Save_CountCleared(&s.game.save), 2);

    char bad[2 * ARC_STATE_LINE_MAX]; /* room for the longest damaged variant */
    size_t hex_at = strlen("gg_adapter_test|0|");
    size_t len = strlen(line);
    for (int kind = 0; kind < 8; kind++) {
        strcpy(bad, line);
        switch (kind) {
        case 0: /* one digit changed: the checksum notices */
            bad[hex_at + 40] = bad[hex_at + 40] == '0' ? '1' : '0';
            break;
        case 1: /* cut short */
            bad[len - 2] = '\0';
            break;
        case 2: /* one digit too many */
            bad[len] = '0';
            bad[len + 1] = '\0';
            break;
        case 3: /* not hex */
            bad[hex_at + 10] = 'z';
            break;
        case 4: /* the number of what was sent is missing */
            memmove(bad + strlen("gg_adapter_test|"), bad + hex_at, len - hex_at + 1);
            break;
        case 5: /* ... or not a number */
            memcpy(bad + strlen("gg_adapter_test|"), "x", 1);
            break;
        case 6: /* ... or far too long */
            snprintf(bad, sizeof(bad), "gg_adapter_test|12345678901|%s", line + hex_at);
            break;
        default: { /* made by a newer build: the checksum is right but the version is not known */
            SaveData newer = good;
            newer.version = (uint16_t)(SAVE_VERSION + 1);
            make_line(bad, sizeof(bad), "gg_adapter_test", 0, newer, true);
            break;
        }
        }
        CHECK(arc_state_set(STATE, OWNER, bad));
        CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_CORRUPT);
        CHECK_EQ_INT(Save_CountCleared(&s.game.save), 0);
        CHECK_EQ_INT(s.sent_score, 0);
    }

    /* the first save of that player replaces the damaged line (and nothing else is lost) */
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_CORRUPT);
    earn_directly(&s, 0);
    CHECK_EQ_INT(profile_lines(), 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(Save_CountCleared(&s.game.save), 1);
    gritty_golf_shutdown(&s);
    clean_up();
}

/* A line with a right checksum but impossible numbers is clamped as Save_Load clamps a file. */
static void test_values_of_a_line_are_clamped(void) {
    clean_up();
    SaveData odd;
    Save_Init(&odd, "GG Adapter Test");
    odd.cleared_mask = 0xFFFFFFFFu; /* more levels than there are */
    odd.best_strokes[0] = -7;
    odd.best_strokes[1] = 3;
    odd.best_time[0] = -1.0f;
    odd.best_time[1] = (float)NAN;
    odd.name[PLAYER_NAME_MAX - 1] = 'x'; /* no terminator */
    char line[ARC_STATE_LINE_MAX + 1];
    make_line(line, sizeof(line), "gg_adapter_test", 0, odd, true);
    CHECK(arc_state_set(STATE, OWNER, line));

    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(Save_CountCleared(&s.game.save), LEVEL_COUNT);
    CHECK(s.game.save.cleared_mask < (1u << LEVEL_COUNT));
    CHECK_EQ_INT(s.game.save.best_strokes[0], 0);
    CHECK(s.game.save.best_time[0] == 0.0f && s.game.save.best_time[1] == 0.0f);
    CHECK(gritty_golf_score(&s) >= 0);
    gritty_golf_shutdown(&s);
    clean_up();
}

/* ---- the files of the layout before the state file ----------------------------------------------------- */
static void write_text(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

static void test_old_files_move_into_the_state_file_once(void) {
    clean_up();
    const char *dat = "./gritty_save_gg_adapter_test.dat";
    const char *sent = "./gritty_save_gg_adapter_test.dat.sent";
    SaveData old;
    Save_Init(&old, "GG Adapter Test");
    Save_RecordClear(&old, 0, 2, 5.0f);
    Save_RecordClear(&old, 3, 4, 12.5f);
    old.play_seconds = 321;
    CHECK(Save_Write(&old, dat)); /* a real file of the old layout, written by the engine itself */
    write_text(sent, "1234\n");
    CHECK(arc_state_set(STATE, "online", "enabled|0")); /* another owner's line must not be touched */

    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(gritty_golf_score(&s), Save_Score(&old));
    CHECK_EQ_INT(s.game.save.play_seconds, 321);
    CHECK_EQ_INT(s.sent_score, 1234);
    CHECK_EQ_INT(s.game.level_idx, 1); /* the first level not cleared */
    CHECK(!file_exists(dat));          /* the new line read back the same: the old files are gone */
    CHECK(!file_exists(sent));
    CHECK_EQ_INT(profile_lines(), 1);
    char text[ARC_STATE_LINE_MAX + 1];
    CHECK(arc_state_get(STATE, "online", text, sizeof(text)));
    CHECK_STR_EQ(text, "enabled|0");
    gritty_golf_shutdown(&s);

    /* the second time the state file is the one that counts: an old file that turns up is left alone */
    SaveData other;
    Save_Init(&other, "GG Adapter Test");
    CHECK(Save_Write(&other, dat));
    gritty_golf_State again;
    gritty_golf_init(&again, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(gritty_golf_score(&again), Save_Score(&old));
    CHECK(file_exists(dat));
    gritty_golf_shutdown(&again);
    clean_up();
}

static void test_old_files_that_are_odd(void) {
    clean_up();
    const char *dat = "./gritty_save_gg_adapter_test.dat";
    const char *sent = "./gritty_save_gg_adapter_test.dat.sent";
    SaveData old;
    Save_Init(&old, "GG Adapter Test");
    Save_RecordClear(&old, 0, 2, 5.0f);

    /* a note that is not a number, or is negative, is "nothing sent" */
    const char *notes[] = {"garbage", "-300\n", ""};
    for (int i = 0; i < 3; i++) {
        CHECK(Save_Write(&old, dat));
        write_text(sent, notes[i]);
        gritty_golf_State s;
        gritty_golf_init(&s, 1);
        CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
        CHECK_EQ_INT(s.sent_score, 0);
        CHECK(gritty_golf_score_to_send(&s) > 0);
        CHECK(!file_exists(dat) && !file_exists(sent));
        gritty_golf_shutdown(&s);
        remove(STATE);
    }

    /* progress without a note: it is recorded on the way out */
    CHECK(Save_Write(&old, dat));
    gritty_golf_State s;
    gritty_golf_init(&s, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(s.sent_score, 0);
    gritty_golf_shutdown(&s);
    remove(STATE);

    /* a damaged save is kept as *.bad, like it always was, and the player starts fresh */
    write_text(dat, "this is not a save file");
    gritty_golf_State broken;
    gritty_golf_init(&broken, 3);
    CHECK_EQ_INT(gritty_golf_open_profile(&broken, "GG Adapter Test", "."), SAVE_CORRUPT);
    CHECK_EQ_INT(gritty_golf_score(&broken), 0);
    CHECK_EQ_INT(broken.game.level_idx, 0);
    CHECK(file_exists("./gritty_save_gg_adapter_test.dat.bad"));
    CHECK(!file_exists(dat));
    gritty_golf_shutdown(&broken);
    remove(STATE);
    remove("./gritty_save_gg_adapter_test.dat.bad");

    /* only the note is left (the save was deleted): what was handed over is not forgotten */
    write_text(sent, "777\n");
    gritty_golf_State only;
    gritty_golf_init(&only, 4);
    CHECK_EQ_INT(gritty_golf_open_profile(&only, "GG Adapter Test", "."), SAVE_NOT_FOUND);
    CHECK_EQ_INT(only.sent_score, 777);
    CHECK_EQ_INT(gritty_golf_score(&only), 0);
    CHECK(!file_exists(sent));
    gritty_golf_shutdown(&only);
    clean_up();
}

/* ---- the score that goes to the hub ------------------------------------------------------------------ */
static void test_the_score_to_send_is_what_is_new(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), 0); /* nothing earned, nothing to record */

    Save_RecordClear(&s.game.save, 0, 3, 10.0f);
    int first = gritty_golf_score(&s);
    CHECK(first > 0);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), first);
    s.finished = true; /* however the player leaves, it is the same number */
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), first);
    s.finished = false;

    gritty_golf_mark_sent(&s);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s),
                 0); /* recorded once: a visit that changes nothing adds no row */

    Save_RecordClear(&s.game.save, 1, 2, 5.0f);
    int second = gritty_golf_score(&s);
    CHECK(second > first);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), second);
    gritty_golf_mark_sent(&s);
    CHECK_EQ_INT(s.sent_score, second);

    Save_RecordClear(&s.game.save, 1, 1, 4.0f); /* a better best on a cleared level counts too */
    CHECK(gritty_golf_score(&s) > second);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), gritty_golf_score(&s));

    s.sent_score =
        second + 5000; /* a lower score than one already handed over is not sent, and not remembered */
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), 0);
    gritty_golf_mark_sent(&s);
    CHECK_EQ_INT(s.sent_score, second + 5000);
    gritty_golf_shutdown(&s);
}

static void test_what_was_handed_over_is_remembered_with_the_profile(void) {
    clean_up();

    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_NOT_FOUND);
    CHECK_EQ_INT(s.sent_score, 0);
    earn_level_zero(&s);
    int score = gritty_golf_score(&s);
    CHECK_EQ_INT(gritty_golf_score_to_send(&s), score);
    gritty_golf_shutdown(&s); /* the player left, but the hub never got to record it (the app was killed) */

    /* the next visit: nothing was remembered as handed over, so the score is still to be sent */
    gritty_golf_State again;
    gritty_golf_init(&again, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&again, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(again.sent_score, 0);
    CHECK_EQ_INT(gritty_golf_score_to_send(&again), score);
    gritty_golf_mark_sent(&again);
    CHECK_EQ_INT(profile_lines(), 1); /* the note is part of the player's line, not a line of its own */
    gritty_golf_shutdown(&again);

    /* the visit after that (or the next launch of the app): that score is known to be recorded */
    gritty_golf_State third;
    gritty_golf_init(&third, 3);
    CHECK_EQ_INT(gritty_golf_open_profile(&third, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(third.sent_score, score);
    CHECK_EQ_INT(gritty_golf_score_to_send(&third), 0);
    CHECK(replay_level(&third, 1));
    CHECK(gritty_golf_score_to_send(&third) > score); /* progress made since is not */
    gritty_golf_shutdown(&third);                     /* the app was killed before the hub recorded it: ... */

    gritty_golf_State later;
    gritty_golf_init(&later, 4);
    CHECK_EQ_INT(gritty_golf_open_profile(&later, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(later.sent_score, score);                                      /* the note did not move */
    CHECK_EQ_INT(gritty_golf_score_to_send(&later), gritty_golf_score(&later)); /* ... so it goes in now */
    gritty_golf_shutdown(&later);
    clean_up();
}

static void test_all_cleared_profile_starts_on_the_last_level(void) {
    clean_up();
    SaveData done;
    Save_Init(&done, "GG Adapter Test");
    for (int i = 0; i < LEVEL_COUNT; i++)
        Save_RecordClear(&done, i, 1, 1.0f);
    char line[ARC_STATE_LINE_MAX + 1];
    make_line(line, sizeof(line), "gg_adapter_test", 0, done, true);
    CHECK(arc_state_set(STATE, OWNER, line));

    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "."), SAVE_OK);
    CHECK_EQ_INT(s.game.level_idx, LEVEL_COUNT - 1);
    gritty_golf_shutdown(&s);
    clean_up();
}

static void test_in_memory_run_writes_no_file(void) {
    clean_up();
    remove("gritty_save.dat");
    remove("gritty_save_player.dat");
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK(replay_level(&s, 0)); /* clearing a level saves; with no path that must not touch the disk */
    step_idle(&s, 120);         /* running seconds make the save differ: shutdown must not flush it either */
    gritty_golf_mark_sent(&s);  /* the note of what was handed over has no place to go either */
    CHECK(s.sent_score > 0 && s.state_path[0] == '\0');
    gritty_golf_shutdown(&s);
    CHECK(!file_exists(STATE));
    CHECK(!file_exists(STATE ".tmp"));
    CHECK(!file_exists("gritty_save.dat"));
    CHECK(!file_exists("gritty_save_player.dat"));
    CHECK(!file_exists("gritty_save_player.dat.sent"));
    CHECK(!file_exists(".sent"));

    /* the same for a profile that was opened without a folder */
    gritty_golf_State nodir;
    gritty_golf_init(&nodir, 2);
    CHECK_EQ_INT(gritty_golf_open_profile(&nodir, "GG Adapter Test", ""), SAVE_NOT_FOUND);
    CHECK_EQ_INT(gritty_golf_open_profile(&nodir, "GG Adapter Test", NULL), SAVE_NOT_FOUND);
    CHECK(replay_level(&nodir, 0));
    gritty_golf_shutdown(&nodir);
    CHECK(!file_exists(STATE));
}

/* A folder that cannot be written: the game plays on, the score still counts in memory, and the write is
 * tried again later instead of 60 times a second. */
static void test_a_write_that_fails_does_not_stop_the_game(void) {
    gritty_golf_State s;
    gritty_golf_init(&s, 1);
    CHECK_EQ_INT(gritty_golf_open_profile(&s, "GG Adapter Test", "no_such_dir"), SAVE_NOT_FOUND);
    CHECK(s.state_path[0] != '\0');
    CHECK(replay_level(&s, 0));
    CHECK(gritty_golf_score(&s) > 0);
    CHECK(s.retry_frame > 0 && s.retry_frame > s.frames - 5); /* it waits before the next try */
    gritty_golf_mark_sent(&s);
    CHECK(s.sent_score > 0);
    gritty_golf_shutdown(&s); /* the last try fails too: no crash */
}

/* ---- monkey ---------------------------------------------------------------------------------------- */
static void test_same_input_same_result(void) {
    gritty_golf_State a, b;
    gritty_golf_init(&a, 9);
    gritty_golf_init(&b, 9);
    ArcadeMonkey ma, mb;
    arcade_monkey_init(&ma, 3);
    arcade_monkey_init(&mb, 3);
    for (int i = 0; i < 3000; i++) {
        ArcadeInput ia, ib;
        arcade_monkey_next(&ma, &ia);
        arcade_monkey_next(&mb, &ib);
        gritty_golf_step(&a, &ia, ARC_DT);
        gritty_golf_step(&b, &ib, ARC_DT);
        a.game.settings.aim_assist = false; /* both treated alike; assist is slow in an unoptimised build */
        b.game.settings.aim_assist = false;
    }
    CHECK_EQ_INT(a.game.level_idx, b.game.level_idx);
    CHECK_EQ_INT(gritty_golf_score(&a), gritty_golf_score(&b));
    CHECK_EQ_INT(a.game.player.strokes, b.game.player.strokes);
    CHECK(memcmp(&a.game.player.ball, &b.game.player.ball, sizeof(a.game.player.ball)) ==
          0); /* bit identical */
    gritty_golf_shutdown(&a);
    gritty_golf_shutdown(&b);
}

/* Random input for `frames` steps; the engine invariants must hold after every single step.
 * Aim assist predicts the whole shot on every step, which is about 20x slower in an unoptimised build, so the
 * long run keeps it off (the monkey can switch it on by clicking the panel button) and a short run lets it
 * be. */
static void run_monkey(unsigned seed, int frames, bool keep_assist_off) {
    gritty_golf_State s;
    gritty_golf_init(&s, seed);
    s.game.settings.aim_assist = !keep_assist_off;
    ArcadeMonkey m;
    arcade_monkey_init(&m, seed + 6);
    int finishes = 0;
    for (int i = 0; i < frames; i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        gritty_golf_step(&s, &in, ARC_DT);
        if (keep_assist_off)
            s.game.settings.aim_assist = false;
        if (gritty_golf_is_over(
                &s)) { /* the ending screen is the one way out: carry on to keep the run long */
            finishes++;
            s.finished = false;
        }
        int send = gritty_golf_score_to_send(&s); /* never negative, and only ever the profile's own score */
        CHECK(send == 0 || send == gritty_golf_score(&s));
        const Ball *ball = &s.game.player.ball;
        CHECK(isfinite(ball->pos.x) && isfinite(ball->pos.y));
        CHECK(isfinite(ball->vel.x) && isfinite(ball->vel.y));
        CHECK(s.game.level_idx >= 0 && s.game.level_idx < LEVEL_COUNT);
        CHECK(s.game.player.strikes >= 0 && s.game.player.strikes <= STRIKES_MAX);
        CHECK(s.game.preview_count >= 0 && s.game.preview_count <= MAX_PREVIEW_POINTS);
        CHECK(gritty_golf_score(&s) >= 0);
    }
    CHECK_EQ_INT(s.frames, frames); /* every step ran: nothing stopped the run early */
    printf("    (seed %u: level %d, score %d, the ending left %d times)\n", seed, s.game.level_idx,
           gritty_golf_score(&s), finishes);
    gritty_golf_shutdown(&s);
}

static void test_monkey_never_breaks_invariants(void) {
    run_monkey(5, 20000, true);
}

static void test_monkey_with_aim_assist(void) {
    run_monkey(8, 800, false);
}

/* ---- the bitmap fonts built into the executable ---------------------------------------------------- */
static bool same_font(const BakedFont *a, const BakedFont *b) {
    if (a->size != b->size || a->line_height != b->line_height || a->cap_height != b->cap_height ||
        a->count != b->count || strcmp(a->atlas, b->atlas) != 0)
        return false;
    for (int i = 0; i < a->count; i++) {
        const BakedGlyph *x = &a->glyphs[i], *y = &b->glyphs[i];
        if (x->codepoint != y->codepoint || x->x != y->x || x->y != y->y || x->w != y->w || x->h != y->h ||
            x->xoff != y->xoff || x->yoff != y->yoff || x->advance != y->advance)
            return false;
    }
    return true;
}

/* Bmfont_Parse (text in memory, what the game uses) and Bmfont_Load (a file) share one parser: same result.
 */
static void test_builtin_fonts_parse_like_the_files(void) {
    static const char *const names[] = {"silkscreen-8", "silkscreen-16"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        char rel[96], path[600], atlas[96];
        snprintf(rel, sizeof(rel), "gritty_golf/font/%s.fnt", names[i]);
        ArcAsset fnt = arc_asset_load("", rel);
        CHECK(fnt.data != NULL && fnt.heap == NULL);
        BakedFont parsed, from_file;
        CHECK(Bmfont_Parse(&parsed, (const char *)fnt.data));
        arc_asset_release(&fnt);
        snprintf(path, sizeof(path), "%s/%s", ARCADE_ASSETS_DIR, rel);
        CHECK(Bmfont_Load(&from_file, path));
        CHECK(same_font(&parsed, &from_file));
        CHECK(parsed.count > 90); /* printable ASCII */
        /* the atlas image the font names is built in too, and is a PNG */
        snprintf(atlas, sizeof(atlas), "gritty_golf/font/%s", parsed.atlas);
        ArcAsset png = arc_asset_load("", atlas);
        CHECK(png.data != NULL && png.size > 8 && memcmp(png.data + 1, "PNG", 3) == 0);
    }
}

static void test_bmfont_parse_rejects_bad_text(void) {
    BakedFont f;
    const char good[] = "# a font\nFONT 8 9 5 2 a.png\n63 0 0 5 5 0 0 6\n65 5 0 5 5 0 0 6\n";
    CHECK(Bmfont_Parse(&f, good));
    CHECK_EQ_INT(f.count, 2);
    CHECK_EQ_INT(Bmfont_Find(&f, 65)->x, 5);
    CHECK_EQ_INT(Bmfont_Find(&f, 'Z')->codepoint, '?');                /* an unknown character shows as '?' */
    CHECK(Bmfont_Parse(&f, "FONT 8 9 5 1 a.png\r\n63 0 0 5 5 0 0 6")); /* CRLF, no newline at the end */
    CHECK(!Bmfont_Parse(&f, ""));                                      /* no header, no glyph */
    CHECK(!Bmfont_Parse(&f, "63 0 0 5 5 0 0 6\n"));                    /* a glyph before the header */
    /* not ascending (the '?' is first, so the binary search would still find it: only the order is wrong) */
    CHECK(!Bmfont_Parse(&f, "FONT 8 9 5 3 a.png\n63 0 0 5 5 0 0 6\n66 5 0 5 5 0 0 6\n65 9 0 5 5 0 0 6\n"));
    CHECK(!Bmfont_Parse(&f, "FONT 8 9 5 1 a.png\n65 0 0 5 5 0 0 6\n")); /* no '?' to fall back on */
    CHECK(
        !Bmfont_Parse(&f, "FONT 8 9 5 1 a.png\n63 0 0 5 five 0 0 6\n")); /* a glyph line with a bad number */
    CHECK_EQ_INT(f.count, 0); /* a failed parse leaves nothing behind */
}

int main(void) {
    RUN(test_canvas_geometry);
    RUN(test_canvas_rects_fit);
    RUN(test_panel_buttons_fit);
    RUN(test_init_is_sane);
    RUN(test_score_formula);
    RUN(test_action_runs_aim_lock_shoot);
    RUN(test_held_action_is_not_a_press);
    RUN(test_click_on_canvas_is_action_but_panels_are_not);
    RUN(test_canvas_icons);
    RUN(test_keys);
    RUN(test_typed_key_repeat_is_debounced);
    RUN(test_panel_buttons);
    RUN(test_stage_select_dialog);
    RUN(test_replay_of_level_zero_scores);
    RUN(test_full_campaign_ends_with_the_action_button);
    RUN(test_profile_roundtrip);
    RUN(test_profiles_share_the_file_with_everyone_else);
    RUN(test_a_better_record_is_saved);
    RUN(test_the_time_played_is_saved_when_the_game_closes);
    RUN(test_only_the_oldest_player_is_forgotten_when_the_file_is_full);
    RUN(test_a_damaged_line_is_never_used);
    RUN(test_values_of_a_line_are_clamped);
    RUN(test_old_files_move_into_the_state_file_once);
    RUN(test_old_files_that_are_odd);
    RUN(test_the_score_to_send_is_what_is_new);
    RUN(test_what_was_handed_over_is_remembered_with_the_profile);
    RUN(test_all_cleared_profile_starts_on_the_last_level);
    RUN(test_in_memory_run_writes_no_file);
    RUN(test_a_write_that_fails_does_not_stop_the_game);
    RUN(test_same_input_same_result);
    RUN(test_monkey_never_breaks_invariants);
    RUN(test_monkey_with_aim_assist);
    RUN(test_builtin_fonts_parse_like_the_files);
    RUN(test_bmfont_parse_rejects_bad_text);
    return TEST_SUMMARY();
}
