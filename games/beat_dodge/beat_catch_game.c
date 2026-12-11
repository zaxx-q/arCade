/* Catch mode of Beat Dodge & Catch - raylib front-end: the run loop and the drawing that is specific to
 * catching. All rules live in beat_catch_logic.c. The song select screen (with the Dodge/Catch switch), the
 * music and the playfield are shared with the dodge mode (beat_dodge_ui.h); here they are used with the
 * "catch" look: hollow rings and a cup. beat_dodge_game.c calls bd_ui_play_catch when the player chose catch.
 */

#include "arcade/gfx.h"
#include "beat_catch_logic.h"
#include "beat_dodge_ui.h"

static beat_catch_State g_state; /* ~34 KB: static, never a local */

/* Health bar under the HUD: green while healthy, yellow below half, red below a quarter. */
static void draw_health(int health) {
    const float x = 40.0f, y = 68.0f, w = 240.0f, h = 16.0f;
    Color c = health > BC_START_HEALTH / 2 ? ARC_COL_GREEN
                                           : (health > BC_START_HEALTH / 4 ? ARC_COL_YELLOW : ARC_COL_RED);
    DrawRectangle((int)x, (int)y, (int)w, (int)h, Fade(ARC_COL_PANEL, 0.9f));
    DrawRectangle((int)x, (int)y, (int)(w * (float)health / (float)BC_START_HEALTH), (int)h, c);
    DrawRectangleLines((int)x, (int)y, (int)w, (int)h, ARC_COL_DIM);
}

static void draw_game(const beat_catch_State *s, float t) {
    float pop = arc_clampf(s->catch_flash / 0.3f, 0.0f, 1.0f);
    bd_ui_draw_field(&s->run, BD_UI_CATCH, t, s->catch_lane, pop);
    if (s->run.hit_flash > 0.0f) /* a missed bead */
        gfx_fill_below(36, Fade(ARC_COL_RED, s->run.hit_flash * 0.8f));
    draw_health(s->health);
    if (s->combo >= 2) {
        int mult = beat_catch_combo_multiplier(s->combo);
        gfx_text_center(TextFormat("combo %d", s->combo), ARC_SCREEN_W / 2, ARC_SCREEN_H - 82, 26,
                        mult > 1 ? ARC_COL_YELLOW : ARC_COL_TEXT);
        if (mult > 1)
            gfx_text_center(TextFormat("x%d", mult), ARC_SCREEN_W / 2, ARC_SCREEN_H - 52, 24, ARC_COL_YELLOW);
    }
    /* song progress under the HUD */
    Rectangle win = arcade_view_bounds(); /* the bar grows across the whole window */
    DrawRectangle((int)win.x, 36, (int)(win.width * arc_clampf(s->run.time / s->run.end_time, 0.0f, 1.0f)), 3,
                  ARC_COL_CYAN);
    if (s->run.time < 2.6f) /* song title card */
        gfx_text_center(s->run.song.title, ARC_SCREEN_W / 2, 250, 54,
                        Fade(ARC_COL_TEXT, arc_clampf((2.6f - s->run.time) / 0.8f, 0.0f, 1.0f)));
    bd_ui_draw_slide_hint(&s->run);
}

GameResult bd_ui_play_catch(const GameContext *ctx, const bd_Song *song, int chart, bool slide) {
    beat_catch_State *s = &g_state;
    beat_catch_use_song(s, song, chart);
    bd_run_set_slide(&s->run, slide);

    Sound tick = {0}; /* metronome for songs without music */
    bool has_music = !ctx->headless && bd_ui_music_start(&s->run);
    bool metronome = !ctx->headless && !has_music && arcade_audio_ready();
    if (metronome)
        tick = gfx_make_tone(880.0f, 0.06f, 0.4f);
    int last_missed = 0; /* a short low tone for every missed bead */
    Sound oops = {0};
    if (!ctx->headless && arcade_audio_ready())
        oops = gfx_make_tone(160.0f, 0.12f, 0.35f);

    arcade_loop_begin(ctx);
    /* two big buttons and a tap on a lane jumps there; with slide control the whole screen is the slider */
    arcade_touch_scheme(slide ? TOUCH_SCHEME_POINTER : TOUCH_SCHEME_LEFT_RIGHT);
    float t = 0.0f;
    while (arcade_loop_running()) {
        ArcadeInput in;
        arcade_poll(&in);
        if (has_music) {
            float mt = bd_ui_music_time();
            if (mt > 0.0f) /* follow the audio clock if the game falls far behind (slow machine) */
                beat_catch_sync(s, mt);
        }
        beat_catch_step(s, &in, ARC_DT);
        if (metronome && s->run.beat_event)
            PlaySound(tick);
        if (s->missed > last_missed && oops.frameCount > 0)
            PlaySound(oops);
        last_missed = s->missed;
        t += ARC_DT;
        arcade_frame_begin();
        draw_game(s, t);
        gfx_hud("BEAT CATCH", beat_catch_score(s),
                TextFormat("%s [%s]   %d BPM", s->run.song.title, s->run.song.charts[s->run.chart].name,
                           s->run.song.bpm));
        arcade_frame_end();
        if (beat_catch_is_over(s))
            break;
    }
    if (has_music)
        bd_ui_music_stop();
    if (metronome)
        UnloadSound(tick);
    if (oops.frameCount > 0)
        UnloadSound(oops);
    bd_ui_report_board(ctx, &s->run);
    GameResult r;
    r.score = beat_catch_score(s);
    r.finished = beat_catch_is_over(s);
    return r;
}
