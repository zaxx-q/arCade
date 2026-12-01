/* Synthwave City - raylib front-end: window loop, HUD, soundtrack and the scripted flight of smoke runs.
 * All rules are in synthwave_city_logic.c; everything on screen except the HUD is in
 * synthwave_city_render_game.c.
 *
 * The game can run two ways, and both use the same step and draw functions below:
 *   - play(): the normal game, started from the hub's archive or by a smoke run (own loop);
 *   - the guest session (synthwave_city_session.h): the hub runs it behind its menu, in the hub's loop. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade/gfx.h"
#include "arcade/synth.h"
#include "synthwave_city_front.h"
#include "synthwave_city_session.h"

/* ------------------------------------------------------------------ soundtrack */

#define SONG_NOTES 2048
#define SONG_TAIL_SECONDS 1.0f /* the last notes ring on past the loop end: folded back onto its start */

#define MUSIC_LEVEL_PLAYING 0.8f /* volume while the player flies */

/* One soundtrack per running game (play() has one, the guest session has another), so they never share a
 * stream. `level` is the volume the track plays at; `muted` overrides it with silence. */
typedef struct Soundtrack {
    bool ready;
    bool muted;
    bool paused;
    float level;
    Music music;
    unsigned char *wav;
} Soundtrack;

/* Renders the loop of the song (bars 16..31 of the first movement) with the core synthesizer and starts it.
 */
static bool music_start(Soundtrack *m, unsigned seed) {
    memset(m, 0, sizeof(*m));
    m->level = MUSIC_LEVEL_PLAYING;
    if (!arcade_audio_ready())
        return false;
    static SwcSong song;
    static SynthNote notes[SONG_NOTES];
    swc_song_init(&song, seed);
    int n = swc_song_synth_notes(&song, SWC_MUSIC_FIRST_BAR, SWC_MUSIC_BARS, SWC_BPM, notes, SONG_NOTES);
    float loop_s = (float)swc_music_seconds();
    size_t loop_frames = synth_frames(loop_s, SYNTH_RATE);
    size_t tail_frames = synth_frames(SONG_TAIL_SECONDS, SYNTH_RATE);
    int16_t *pcm = (int16_t *)MemAlloc((unsigned int)((loop_frames + tail_frames) * sizeof(int16_t)));
    size_t bytes = synth_wav_bytes(loop_frames);
    m->wav = (unsigned char *)MemAlloc((unsigned int)bytes);
    if (pcm == NULL || m->wav == NULL) {
        if (pcm != NULL)
            MemFree(pcm);
        if (m->wav != NULL)
            MemFree(m->wav);
        m->wav = NULL;
        return false;
    }
    SynthOptions o;
    o.rate = SYNTH_RATE;
    o.bpm = (float)SWC_BPM;
    o.drums = true;
    o.drums_from = 0.0f;
    o.drums_to = loop_s;
    synth_render(notes, (size_t)n, &o, pcm, loop_frames + tail_frames);
    int16_t *out = (int16_t *)(m->wav + 44);
    for (size_t i = 0; i < loop_frames; i++) { /* fold the tail onto the start: a seamless loop */
        int v = pcm[i] + (i < tail_frames ? pcm[loop_frames + i] : 0);
        out[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
    }
    MemFree(pcm);
    synth_wav_header(loop_frames, SYNTH_RATE, m->wav);
    m->music = LoadMusicStreamFromMemory(".wav", m->wav, (int)bytes);
    if (!IsMusicValid(m->music)) {
        MemFree(m->wav);
        m->wav = NULL;
        return false;
    }
    m->music.looping = true;
    SetMusicVolume(m->music, m->level);
    PlayMusicStream(m->music);
    m->ready = true;
    return true;
}

/* Keeps the audio streaming and re-aligns the beat clock when it drifts from what is playing. */
static void music_update(Soundtrack *m, synthwave_city_State *s) {
    if (!m->ready || m->paused)
        return;
    UpdateMusicStream(m->music);
    double played = (double)GetMusicTimePlayed(m->music);
    if (played < 0.3)
        return;
    played = fmod(played, swc_music_seconds());
    if (fabs(swc_wrap_delta(played, s->beat_time, swc_music_seconds())) > 0.06)
        swc_sync_beat(s, played);
}

static void music_apply_volume(const Soundtrack *m) {
    if (m->ready)
        SetMusicVolume(m->music, m->muted ? 0.0f : m->level);
}

static void music_set_muted(Soundtrack *m, bool muted) {
    m->muted = muted;
    music_apply_volume(m);
}

static void music_set_level(Soundtrack *m, float level) {
    m->level = level;
    music_apply_volume(m);
}

static void music_set_paused(Soundtrack *m, bool paused) {
    if (m->ready && m->paused != paused) {
        if (paused)
            PauseMusicStream(m->music);
        else
            ResumeMusicStream(m->music);
    }
    m->paused = paused;
}

static void music_stop(Soundtrack *m) {
    if (m->ready) {
        StopMusicStream(m->music);
        UnloadMusicStream(m->music);
    }
    if (m->wav != NULL)
        MemFree(m->wav);
    memset(m, 0, sizeof(*m));
}

/* ------------------------------------------------------------------ the scripted flight of smoke runs */

/* Smoke runs replace the random "monkey" with a short film that touches every control: the tour, the three
 * moods, free flight with a boost, glides to viewpoints, a look-around drag, hiding the UI, going back to the
 * tour (the join and the blend), the three quality tiers and the states of the layer switch. It repeats every
 * 900 frames.
 * The frame at 299 (the default smoke length) shows a canyon flight in the Miami mood. */
static void scripted_input(int frame, ArcadeInput *in) {
    int f = frame % 900;
    arcade_input_clear(in);
    switch (f) {
    case 20:
    case 24:
        in->typed = 'h'; /* the UI away for four frames, and back */
        break;
    case 100:
        in->typed = 't'; /* midnight */
        break;
    case 160:
        in->typed = '2'; /* Downtown Canyon */
        break;
    case 250:
        in->typed = 't'; /* miami */
        break;
    case 330:
        in->typed = '5'; /* Megatower */
        break;
    case 420:
        in->typed = 't'; /* back to sunset */
        break;
    case 470:
        in->typed = '3'; /* Rooftop */
        break;
    case 560:
        in->typed = '4'; /* Panorama */
        break;
    case 650:
        in->typed = '6'; /* Plaza */
        break;
    case 760:
        in->action = in->action_pressed = true; /* back to the tour */
        break;
    case 790:
    case 800:
    case 810:
        in->typed = 'v'; /* medium, low, high again (the GPU renderer only; the CPU one has no tiers) */
        break;
    case 840:
    case 850:
    case 860:
    case 870:
    case 880:
    case 890:
        in->typed = 'l'; /* beams, air, street, holograms, nothing, everything again */
        break;
    default:
        break;
    }
    if (f >= 165 && f < 330) { /* flying: forward, a boost for a while, gentle weave, a metre or two */
        in->move_y = -1.0f;
        in->move_x = 0.06f * sinf((float)f * 0.05f);
        in->alt = f >= 200 && f < 260;
    }
    if (f >= 335 && f < 420) {
        in->move_y = -1.0f;
        in->move_x = 0.4f;
    }
    if (f >= 560 && f < 650) { /* a slow look-around: the mouse button is held and the pointer drifts */
        in->fire = true;
        in->aim_x = 600.0f + (float)(f - 560) * 4.0f;
        in->aim_y = 360.0f + 30.0f * sinf((float)f * 0.1f);
    }
    if (f >= 480 && f < 560) {
        in->move_y = -0.5f;
    }
}

/* ------------------------------------------------------------------ renderer choice and debug switches */

/* The GPU renderer runs on a real OpenGL 3.3 context; the software rasteriser of the headless smoke run (and
 * a GPU that cannot make the render targets) gets the CPU renderer, which looks the same everywhere. */
enum { RENDERER_CPU_ONLY, RENDERER_CPU, RENDERER_GPU };

/* Headless runs only: environment variables steer the verification harness (not available to players).
 *   SWC_RENDERER=cpu|gpu   SWC_VIEW=1..6 (fly nowhere: stay at that viewpoint)   SWC_MOOD=0..2
 *   SWC_FREEZE=seconds (stops the clock)   SWC_LAYERS=bits (1 sky, 2 legacy city, 4 buildings, 8 beams, 16
 * ground, 32 air traffic, 64 street life, 128 holograms)   SWC_POST=0 SWC_BLOOM=0 SWC_REFLECT=0
 *   SWC_LIVE=0..15 (the layer switch of the L key: 1 beams, 2 air traffic, 4 street life, 8 holograms; either
 *   renderer)
 *   SWC_POSE=x,y,z,yaw,pitch[,roll[,fov]] (stay at this pose instead of a viewpoint; roll in radians, fov in
 *   degrees, 62 by default)
 *   SWC_KEYS=frame:char,... (press these keys at these frames, e.g. "20:n,40:h"; at most 16)
 *   SWC_TIER=low|medium|high (the V key's state, "high" by default)   SWC_MSAA=0 (no multisampling)
 *   SWC_INTERACTIVE=1 (behave like a real window: the adaptive render scale and the start-up work spread over
 *   frames; off in harness runs, whose frame times mean nothing and whose first frame must be complete) */
typedef struct DebugSwitches {
    bool on;
    int view;      /* -1: none */
    int mood;      /* -1: none */
    double freeze; /* < 0: none */
    bool force_cpu;
    int live; /* the layer switch's mask */
    bool has_pose;
    double pose[5];
    double pose_roll, pose_fov;
    int key_frame[16], key_char[16], key_count;
    SwcTier tier;
    bool msaa;
    bool interactive;
} DebugSwitches;

static double env_number(const char *name, double fallback) {
    const char *v = getenv(name);
    return v != NULL && v[0] != '\0' ? atof(v) : fallback;
}

static DebugSwitches debug_read(bool headless) {
    DebugSwitches d;
    memset(&d, 0, sizeof(d));
    d.view = -1;
    d.mood = -1;
    d.freeze = -1.0;
    d.live = (int)SWC_LIVE_ALL;
    d.pose_fov = SWC_FOV_DEG;
    d.tier = swc_default_tier(arcade_touch_ui()); /* "high" on a computer, "low" on a phone */
    d.msaa = true;
    if (!headless)
        return d;
    d.on = true;
    d.view = (int)env_number("SWC_VIEW", 0.0) - 1;
    d.mood = (int)env_number("SWC_MOOD", -1.0);
    d.freeze = env_number("SWC_FREEZE", -1.0);
    const char *r = getenv("SWC_RENDERER");
    d.force_cpu = r != NULL && strcmp(r, "cpu") == 0;
    d.live = (int)env_number("SWC_LIVE", (double)SWC_LIVE_ALL);
    const char *pose = getenv("SWC_POSE");
    if (pose != NULL && sscanf(pose, "%lf,%lf,%lf,%lf,%lf,%lf,%lf", &d.pose[0], &d.pose[1], &d.pose[2],
                               &d.pose[3], &d.pose[4], &d.pose_roll, &d.pose_fov) >= 5)
        d.has_pose = true;
    for (const char *k = getenv("SWC_KEYS"); k != NULL && *k != '\0' && d.key_count < 16;) {
        int frame = 0, n = 0;
        char c = 0;
        if (sscanf(k, "%d:%c%n", &frame, &c, &n) < 2)
            break;
        d.key_frame[d.key_count] = frame;
        d.key_char[d.key_count++] = c;
        k += n;
        if (*k == ',')
            k++;
    }
    swc_tier_from_name(getenv("SWC_TIER"), &d.tier);
    d.msaa = env_number("SWC_MSAA", 1.0) != 0.0;
    d.interactive = env_number("SWC_INTERACTIVE", 0.0) != 0.0;
    return d;
}

/* ------------------------------------------------------------------ renderer choice at start-up */

/* What the start-up check and the player have decided, for as long as the program runs: a second run on the
 * same device (the hub's backdrop first, then the game from the archive) does not ask the same question
 * again. */
static struct {
    bool gpu_given_up;     /* the check found the GPU renderer too slow: new runs start on the CPU renderer */
    bool player_chose_gpu; /* the player pressed G to get the GPU renderer: it stays, and nothing checks it */
} g_choice;

/* The renderer a run starts on: the GPU one when the machine has it, unless the start-up check has given it
 * up (and the player has not asked for it back). */
static int starting_renderer(bool gpu_ready, bool force_cpu) {
    if (!gpu_ready)
        return RENDERER_CPU_ONLY;
    if (force_cpu || (g_choice.gpu_given_up && !g_choice.player_chose_gpu))
        return RENDERER_CPU;
    return RENDERER_GPU;
}

/* The start-up check runs on a phone only, in a real window, and only while the GPU renderer is the one the
 * run started on, by itself: a player who has asked for it is not second-guessed. */
static void watch_begin(SwcStartupWatch *w, int renderer, bool interactive) {
    swc_watch_init(w);
    if (!arcade_touch_ui() || !interactive || renderer != RENDERER_GPU || g_choice.player_chose_gpu)
        swc_watch_close(w);
}

/* ------------------------------------------------------------------ HUD */

/* The HUD is laid out on the hub's 1280 x 720 design canvas, like every other screen: arcade_frame_begin()
 * scales that canvas to the window, so the text keeps its place and its proportions in a window of any size.
 * Only the picture itself fills the whole window (see game_draw). */
#define SHADE_TOP 540
#define SHADE_STRIPS 18
#define SHADE_STRIP_H 10 /* the shade covers y = 540..720, darkest at the bottom */

typedef struct HudInfo {
    int renderer;
    unsigned live;    /* the layer switch (the L key) */
    SwcTier tier;     /* the quality tier (the V key) */
    double scale;     /* the scene's share of the window's pixels per side */
    int msaa;         /* samples in use */
    char toast[48];   /* the last L or V press's new state, for a moment */
    bool grabbed;     /* the mouse is grabbed: the cursor is hidden and the mouse looks */
    float toast_left; /* seconds the toast stays */
} HudInfo;

/* One drawn frame of the start-up check. When the GPU renderer cannot keep up even with the picture at its
 * smallest, the run falls back to the CPU renderer, once; G brings the GPU back, and then nothing sends it
 * away again. */
static void watch_frame(SwcStartupWatch *w, int *renderer, SwcTier tier, HudInfo *hud) {
    /* While the check is open the render scale steps down in a hurry: the check needs it at its floor */
    swc_gpu_set_urgent(w->open && *renderer == RENDERER_GPU);
    if (!w->open || *renderer != RENDERER_GPU)
        return;
    double seconds = (double)GetFrameTime();
    bool at_floor = swc_gpu_render_scale() <= swc_quality(tier)->min_render_scale + 1e-6;
    if (!swc_watch_update(w, seconds * 1000.0, seconds, at_floor))
        return;
    *renderer = RENDERER_CPU;
    g_choice.gpu_given_up = true;
    snprintf(hud->toast, sizeof(hud->toast), "GPU TOO SLOW   CPU CITY   G: GPU again");
    hud->toast_left = 6.0f;
}

/* The G key: the other renderer. The check is over from here: the player is driving. */
static void renderer_toggle(int *renderer, SwcStartupWatch *w, HudInfo *hud) {
    swc_watch_close(w);
    *renderer = *renderer == RENDERER_GPU ? RENDERER_CPU : RENDERER_GPU;
    g_choice.player_chose_gpu = *renderer == RENDERER_GPU;
    snprintf(hud->toast, sizeof(hud->toast), "RENDERER   %s CITY", *renderer == RENDERER_GPU ? "GPU" : "CPU");
    hud->toast_left = 2.5f;
}

/* The phone's controls: the whole screen is the fingers' (see touch.h, TOUCH_SCHEME_FINGERS), and the few
 * hotkeys that matter on a phone are buttons: G the renderer, V the quality (GPU renderer only), T the mood,
 * and B back to the tour while flying. The keyboard button opens the on-screen keyboard for the rest. Asked
 * for every frame: it follows the state. Nothing happens on a computer. */
static void touch_setup(const synthwave_city_State *s, int renderer, bool gpu_ready) {
    if (!arcade_touch_ui())
        return;
    arcade_touch_scheme(TOUCH_SCHEME_FINGERS);
    char keys[TOUCH_MAX_KEYS + 1];
    int n = 0;
    if (gpu_ready)
        keys[n++] = 'G';
    if (renderer == RENDERER_GPU)
        keys[n++] = 'V';
    keys[n++] = 'T';
    if (!s->touring)
        keys[n++] = 'B';
    keys[n] = '\0';
    arcade_touch_keys(keys);
}

static void draw_overlay(const synthwave_city_State *s, float t, const HudInfo *h, const char *esc_does) {
    double speed = sqrt(s->cam.vx * s->cam.vx + s->cam.vy * s->cam.vy + s->cam.vz * s->cam.vz);
    /* a soft shade behind the text, so it stays readable over bright sky; it runs across the whole window,
     * and down to its bottom edge when the window is taller than 16:9 */
    Rectangle win = arcade_view_bounds();
    int shade_x = (int)floorf(win.x), shade_w = (int)ceilf(win.width) + 1;
    for (int i = 0; i < SHADE_STRIPS;
         i++) { /* plain strips: a gradient quad is not blended right by the CPU rasteriser */
        float f = (float)(i + 1) / (float)SHADE_STRIPS;
        int y0 = SHADE_TOP + i * SHADE_STRIP_H, y1 = SHADE_TOP + (i + 1) * SHADE_STRIP_H;
        if (i == SHADE_STRIPS - 1)
            y1 = (int)ceilf(win.y + win.height) + 1;
        DrawRectangle(shade_x, y0, shade_w, y1 - y0, Fade(BLACK, 0.62f * f * sqrtf(f)));
    }
    /* The left of the text: on a phone the back button sits in the bottom left corner (48 from the screen's
     * edge, 28 in radius), and the text starts to its right. */
    const float lx = arcade_touch_ui() ? fmaxf(24.0f, arcade_view_bounds().x + 118.0f) : 24.0f;
    const char *mode = s->touring ? "TOUR" : "FLY";
    char gpu[64] = "";
    if (h->renderer == RENDERER_GPU) { /* the tier, and what it costs the picture: MSAA, a reduced scale */
        int n = snprintf(gpu, sizeof(gpu), "   GPU %s", swc_tier_label(h->tier));
        if (h->msaa > 0 && n > 0 && n < (int)sizeof(gpu))
            n += snprintf(gpu + n, sizeof(gpu) - (size_t)n, "   MSAA %dx", h->msaa);
        if (h->scale < 0.995 && n > 0 && n < (int)sizeof(gpu))
            snprintf(gpu + n, sizeof(gpu) - (size_t)n, "   RES %.0f%%", h->scale * 100.0);
    }
    gfx_text(TextFormat("%s   ALT %.0f m   SPEED %.0f km/h   %.1f km   CITY %u%s%s%s%s", mode, s->cam.y,
                        speed * 3.6, s->distance / 1000.0, (unsigned)s->city.seed, gpu,
                        h->live != SWC_LIVE_ALL ? "   " : "",
                        h->live != SWC_LIVE_ALL ? swc_layers_label(h->live) : "",
                        h->grabbed ? "   MOUSE GRABBED (ESC frees it)" : ""),
             lx, 650, 18, ARC_COL_CYAN);
    if (h->toast_left > 0.0f) /* the new state, for a moment, also when it is back to the start */
        gfx_text(h->toast, lx, 600, 20,
                 Fade(ARC_COL_YELLOW, h->toast_left > 0.5f ? 0.95f : h->toast_left * 1.9f));
    if (t < 14.0f) {
        Color hint = Fade(ARC_COL_TEXT, 0.8f * (1.0f - t / 14.0f) + 0.15f);
        const char *line1;
        if (arcade_touch_ui()) { /* the web version's touch screen */
            line1 = s->touring ? "DRAG: look   PINCH: zoom   DOUBLE TAP: fly"
                               : "HOLD: fly   2ND FINGER: boost   DRAG (EITHER): look   B: back to the tour";
        } else if (s->touring) {
            line1 = h->grabbed
                        ? "DRAG: look   WHEEL: zoom   DOUBLE CLICK or WASD: fly   ESC: free the mouse   "
                          "SPACE: stop the tour"
                        : "DRAG: look   WHEEL: zoom   DOUBLE CLICK or WASD: fly   SPACE: stop the tour";
        } else {
            line1 = h->grabbed
                        ? "MOUSE: look   WASD: fly   Q / E: down / up   SHIFT: boost   WHEEL: speed   "
                          "ESC: free the mouse"
                        : "WASD: fly   Q / E: down / up   SHIFT: boost   CLICK: grab the mouse to look   "
                          "WHEEL: speed   SPACE: tour";
        }
        const char *line2;
        if (arcade_touch_ui())
            line2 =
                h->renderer == RENDERER_CPU_ONLY
                    ? "T: mood   keyboard button: 1-6 views, N new city, H hide UI, L layers, M mute"
                    : "G: renderer   V: quality   T: mood   keyboard button: 1-6 views, N new city, H hide, "
                      "L layers, M mute";
        else if (h->renderer == RENDERER_CPU_ONLY)
            line2 = TextFormat(
                "1-6: viewpoints   T: mood   N: new city   H: hide UI   L: layers   M: mute   ESC: %s",
                esc_does);
        else
            line2 =
                TextFormat("1-6: viewpoints   T: mood   N: new city   H: hide UI   L: layers   G: renderer   "
                           "V: quality   M: mute   ESC: %s",
                           esc_does);
        gfx_text(line1, lx, 676, 16, hint);
        gfx_text(line2, lx, 696, 16, hint);
    }
    if (s->view >= 0 && !s->touring)
        gfx_text(s->views[s->view].name, lx, 626, 20, Fade(ARC_COL_MAGENTA, 0.9f));
}

/* ------------------------------------------------------------------ one frame of the game */

/* One step as play() and the guest session both run it: the key the front-end owns (M), the rules, and the
 * audio (which also re-aligns the beat clock with what is playing). */
static void game_step(synthwave_city_State *s, Soundtrack *m, const ArcadeInput *in, float dt) {
    if (in->typed == 'm' || in->typed == 'M')
        music_set_muted(m, !m->muted);
    synthwave_city_step(s, in, dt);
    music_update(m, s);
}

/* One picture: the city, and on top of it the HUD when `hud` is set. `scene_time` drives things that move on
 * their own (search lights), `hud_time` fades the controls help. */
static void game_draw(const synthwave_city_State *s, float scene_time, bool hud, float hud_time,
                      const HudInfo *h, const char *esc_does) {
    /* The picture is rendered for the real window (its own resolution, its own aspect ratio), so it is drawn
     * outside the design canvas: in window pixels, filling every pixel of the window. */
    arcade_native_begin();
    ClearBackground(BLACK);
    if (h->renderer == RENDERER_GPU) {
        swc_gpu_note_frame((double)GetFrameTime()); /* for the adaptive render scale */
        swc_render_scene_gpu(s, (double)scene_time);
    } else {
        swc_render_scene(s, (double)scene_time);
    }
    arcade_native_end();
    if (hud) {
        gfx_hud("Synthwave City", synthwave_city_score(s), swc_mood_name(s->mood));
        draw_overlay(s, hud_time, h, esc_does);
    }
}

/* ------------------------------------------------------------------ the mouse grab */

/* Looking around is measured in window pixels: the same drag turns the camera by the same angle in a small
 * window and on a 4K screen, as it always did. arcade_poll() maps the mouse into the design canvas, which a
 * bigger window would make slower, so the look gets the window's own pixels back. (A finger's drag is
 * measured in the canvas's units, as the touch module reports it: the logic knows.) */
static void window_aim(ArcadeInput *in) {
    if (arcade_touch_ui())
        return; /* a finger's pointer stays in design units: the logic's gestures are scaled for them */
    Vector2 m = arcade_window_mouse();
    in->aim_x = m.x;
    in->aim_y = m.y;
}

/* Grabbing the mouse hides the cursor and keeps it in the window, so that moving the mouse looks around
 * without a button held (what pointer lock does in the web version). It is asked for by a click in free
 * flight or by the double click that takes over from the tour (the logic's grab_wanted), never at the start.
 */
static void mouse_grab(synthwave_city_State *s, bool *grabbed, HudInfo *hud) {
    if (*grabbed || !IsWindowFocused())
        return;
    DisableCursor();
    *grabbed = true;
    hud->grabbed = true;
    swc_set_pointer_lock(s, true);
    snprintf(hud->toast, sizeof(hud->toast), "MOUSE GRABBED   ESC frees it");
    hud->toast_left = 2.5f;
}

static void mouse_free(synthwave_city_State *s, bool *grabbed, HudInfo *hud) {
    if (!*grabbed)
        return;
    EnableCursor();
    *grabbed = false;
    hud->grabbed = false;
    swc_set_pointer_lock(s, false);
    snprintf(hud->toast, sizeof(hud->toast), "MOUSE FREE   click to grab it again");
    hud->toast_left = 2.5f;
}

/* The loop condition. ESC frees a grabbed mouse first, as it leaves pointer lock in the browser; the next ESC
 * leaves the game. (Smoke runs never grab, so they use the core's condition unchanged.) */
static bool loop_running(synthwave_city_State *s, bool *grabbed, HudInfo *hud) {
    if (*grabbed && IsKeyPressed(KEY_ESCAPE)) {
        mouse_free(s, grabbed, hud);
        return !WindowShouldClose();
    }
    return arcade_loop_running();
}

/* ------------------------------------------------------------------ the game */

static GameResult play(const GameContext *ctx) {
    static synthwave_city_State s; /* about 2.5 MB: static, like every big state in arCade */
    static Soundtrack music;
    unsigned city_seed = ctx->headless ? ctx->seed : SWC_DEFAULT_SEED;
    synthwave_city_init(&s, city_seed);
    swc_render_init();
    DebugSwitches dbg = debug_read(ctx->headless);
    int renderer = RENDERER_CPU_ONLY;
    bool gpu_ready = false;
    if (swc_gpu_available())
        gpu_ready = swc_gpu_init();
    renderer = starting_renderer(gpu_ready, dbg.force_cpu);
    if (dbg.on && gpu_ready) {
        SwcGpuDebug g = {(int)env_number("SWC_LAYERS", 255.0), env_number("SWC_POST", 1.0) != 0.0,
                         env_number("SWC_BLOOM", 1.0) != 0.0, env_number("SWC_REFLECT", 1.0) != 0.0,
                         dbg.msaa};
        swc_gpu_set_debug(&g);
    }
    SwcTier tier =
        dbg.tier; /* the default of the device (swc_default_tier) unless a harness says otherwise */
    if (gpu_ready) {
        swc_gpu_set_tier(tier);
        swc_gpu_set_interactive(!ctx->headless || dbg.interactive); /* a harness run is not a real window */
    }
    SwcStartupWatch watch; /* the phone's start-up check: is the GPU renderer too slow? */
    watch_begin(&watch, renderer, !ctx->headless || dbg.interactive);
    unsigned live =
        (unsigned)dbg.live & SWC_LIVE_ALL; /* the layer switch: everything on unless a harness says so */
    swc_live_layers_set(live);
    HudInfo hud;
    memset(&hud, 0, sizeof(hud));
    if (dbg.view >= 0 && dbg.view < SWC_VIEW_COUNT)
        swc_goto_view(&s, dbg.view);
    if (dbg.has_pose)
        swc_place_camera(&s, dbg.pose[0], dbg.pose[1], dbg.pose[2], dbg.pose[3], dbg.pose[4]);
    if (dbg.mood >= 0)
        s.mood = dbg.mood;
    music_start(&music, city_seed);
    arcade_loop_begin(ctx); /* REQUIRED: resets the frame counter and smoke-test state */
    float t = 0.0f;
    bool ui_hidden = false; /* H or P: the picture alone, for screenshots */
    unsigned rolls = 0;     /* cities rolled so far with N */
    bool grabbed = false;   /* the mouse is grabbed (the cursor is hidden) */
    while (loop_running(&s, &grabbed, &hud)) {
        if (grabbed && !IsWindowFocused())
            mouse_free(&s, &grabbed, &hud); /* the cursor goes back to the desktop with the focus */
        ArcadeInput in;
        touch_setup(&s, renderer, gpu_ready);
        if (ctx->headless && (dbg.view >= 0 || dbg.has_pose))
            arcade_input_clear(&in); /* hold still at the chosen viewpoint */
        else if (ctx->headless)
            scripted_input(arcade_frame_index(), &in);
        else {
            arcade_poll(&in);
            window_aim(&in);
        }
        for (int k = 0; k < dbg.key_count; k++)
            if (dbg.key_frame[k] == arcade_frame_index() && in.typed == 0)
                in.typed = dbg.key_char[k];
        if (in.typed == 'm' || in.typed == 'M')
            music_set_muted(&music, !music.muted);
        if (in.typed == 'h' || in.typed == 'H' || in.typed == 'p' || in.typed == 'P')
            ui_hidden = !ui_hidden;
        if (in.typed == 'n' || in.typed == 'N') {
            /* A new city, as in the web version: the tour starts over in it and the soundtrack is its own.
             * The seed is drawn from the launch seed and the count, so a smoke run rolls the same cities
             * every time. */
            uint32_t draw[2] = {(uint32_t)ctx->seed, ++rolls};
            city_seed = swc_roll_seed(city_seed, swc_hash_ints(draw, 2));
            swc_new_city(&s, city_seed);
            if (dbg.has_pose)
                swc_place_camera(&s, dbg.pose[0], dbg.pose[1], dbg.pose[2], dbg.pose[3], dbg.pose[4]);
            music_stop(&music);
            music_start(&music, city_seed);
            snprintf(hud.toast, sizeof(hud.toast), "NEW CITY   %u", city_seed);
            hud.toast_left = 2.5f;
        }
        if ((in.typed == 'g' || in.typed == 'G') && gpu_ready)
            renderer_toggle(&renderer, &watch, &hud);
        if (in.typed == 'l' || in.typed == 'L') {
            live = swc_layers_next(live);
            swc_live_layers_set(live);
            snprintf(hud.toast, sizeof(hud.toast), "LAYERS   %s", swc_layers_label(live));
            hud.toast_left = 2.5f;
        }
        if ((in.typed == 'v' || in.typed == 'V') && gpu_ready && renderer == RENDERER_GPU) {
            swc_watch_close(&watch); /* a player who changes the quality is driving */
            tier = swc_tier_next(tier);
            swc_gpu_set_tier(tier);
            snprintf(hud.toast, sizeof(hud.toast), "QUALITY   %s", swc_tier_label(tier));
            hud.toast_left = 2.5f;
        }
        game_step(&s, &music, &in, ARC_DT);
        if (s.grab_wanted) {
            s.grab_wanted = false;
            if (!ctx->headless) /* a smoke run has no cursor to grab */
                mouse_grab(&s, &grabbed, &hud);
        }
        if (dbg.has_pose) { /* a harness holds the lean and the lens too */
            s.roll = dbg.pose_roll;
            s.fov = dbg.pose_fov;
        }
        if (dbg.mood >= 0)
            s.mood = dbg.mood;
        if (dbg.freeze >= 0.0)
            s.clock = dbg.freeze;
        if (dbg.freeze >= 0.0)
            s.beat_time = dbg.freeze; /* the web version's beat on a frozen clock: time * BPM / 60 */
        t += ARC_DT;
        hud.toast_left = hud.toast_left > ARC_DT ? hud.toast_left - ARC_DT : 0.0f;
        hud.renderer = renderer;
        hud.live = live;
        hud.tier = tier;
        hud.scale = renderer == RENDERER_GPU ? swc_gpu_render_scale() : 1.0;
        hud.msaa = renderer == RENDERER_GPU ? swc_gpu_msaa_samples() : 0;
        arcade_frame_begin();
        game_draw(&s, t, !ui_hidden, t, &hud, "leave");
        arcade_frame_end();                         /* REQUIRED instead of EndDrawing() */
        watch_frame(&watch, &renderer, tier, &hud); /* GetFrameTime() now holds the frame just shown */
    }
    if (grabbed)
        EnableCursor(); /* the hub gets its cursor back */
    music_stop(&music);
    swc_live_layers_set(SWC_LIVE_ALL); /* the switch is the player's, not the next run's */
    swc_gpu_shutdown();
    swc_render_shutdown();
    GameResult r;
    r.score = synthwave_city_score(&s);
    /* an endless flight: leaving with ESC is the only way out, so it ends the run and the whole kilometres
     * flown are the score. Less than one kilometre has nothing to record. */
    r.finished = r.score > 0;
    return r;
}

/* ------------------------------------------------------------------ the guest session (hosted by the hub) */

/* Volume while the hub's menu is in front: a quiet bed under it, not a wall of sound. */
#define MUSIC_LEVEL_BEHIND_MENU 0.3f

typedef struct Guest {
    bool active;
    bool player_flies; /* the player holds the camera */
    bool hand_back;    /* the camera was just given back: the next step lets the drone take it again */
    bool ui_hidden;
    bool grabbed;   /* the mouse is grabbed (cursor hidden, pointer lock) */
    float time;     /* seconds since the session began: drives things that move on their own */
    float hud_time; /* seconds since the player took the camera: fades the controls help */
    int renderer;
    bool gpu_ready;
    SwcTier tier;
    SwcStartupWatch watch;
    HudInfo hud;
    Soundtrack music;
} Guest;

static Guest g_guest;
static synthwave_city_State g_guest_state; /* about 2.5 MB: static, and separate from play()'s */

void swc_session_begin(unsigned seed) {
    if (g_guest.active)
        swc_session_end();
    memset(&g_guest, 0, sizeof(g_guest));
    synthwave_city_init(&g_guest_state, seed);
    swc_render_init();
    g_guest.renderer = RENDERER_CPU_ONLY;
    g_guest.tier = swc_default_tier(arcade_touch_ui()); /* the hub backdrop: the lowest tier on a phone */
    if (swc_gpu_available())
        g_guest.gpu_ready = swc_gpu_init();
    g_guest.renderer = starting_renderer(g_guest.gpu_ready, false);
    if (g_guest.gpu_ready) {
        swc_gpu_set_tier(g_guest.tier);
        swc_gpu_set_interactive(true);
    }
    watch_begin(&g_guest.watch, g_guest.renderer, true);
    music_start(&g_guest.music, seed); /* silent if there is no audio device: the game still runs */
    music_set_level(&g_guest.music, MUSIC_LEVEL_BEHIND_MENU);
    g_guest.active = true;
}

void swc_session_end(void) {
    if (!g_guest.active)
        return;
    if (g_guest.grabbed)
        mouse_free(&g_guest_state, &g_guest.grabbed, &g_guest.hud);
    music_stop(&g_guest.music);
    swc_gpu_shutdown();
    swc_render_shutdown();
    memset(&g_guest, 0, sizeof(g_guest));
}

bool swc_session_active(void) {
    return g_guest.active;
}

void swc_session_set_control(bool player) {
    Guest *g = &g_guest;
    if (!g->active || g->player_flies == player)
        return;
    g->player_flies = player;
    if (player) {
        g->hud_time = 0.0f; /* the controls help shows again each time the player takes the camera */
        g->hand_back = false;
    } else {
        if (g->grabbed)
            mouse_free(&g_guest_state, &g->grabbed, &g->hud);
        g->hand_back = true;
    }
    music_set_level(&g->music, player ? MUSIC_LEVEL_PLAYING : MUSIC_LEVEL_BEHIND_MENU);
}

void swc_session_update(const ArcadeInput *in, float dt) {
    Guest *g = &g_guest;
    if (!g->active)
        return;
    ArcadeInput idle;
    ArcadeInput flown;
    if (!g->player_flies || in == NULL) { /* nobody flies: empty input, so only the drone moves the camera */
        arcade_input_clear(&idle);
        if (g->hand_back && !g_guest_state.touring)
            idle.action_pressed = true; /* the same press as Space: the drone takes the camera from here */
        g->hand_back = false;
        in = &idle;
    } else {
        flown = *in;
        window_aim(&flown); /* the hub polled the mouse in design pixels: see window_aim */
        in = &flown;
    }
    if (in->typed == 'h' || in->typed == 'H' || in->typed == 'p' || in->typed == 'P')
        g->ui_hidden = !g->ui_hidden;
    if ((in->typed == 'g' || in->typed == 'G') && g->gpu_ready)
        renderer_toggle(&g->renderer, &g->watch, &g->hud);
    if (in->typed == 'l' || in->typed == 'L') {
        unsigned live = swc_layers_next(swc_live_layers());
        swc_live_layers_set(live);
        snprintf(g->hud.toast, sizeof(g->hud.toast), "LAYERS   %s", swc_layers_label(live));
        g->hud.toast_left = 2.5f;
    }
    if ((in->typed == 'v' || in->typed == 'V') && g->gpu_ready && g->renderer == RENDERER_GPU) {
        swc_watch_close(&g->watch); /* a player who changes the quality is driving */
        g->tier = swc_tier_next(g->tier);
        swc_gpu_set_tier(g->tier);
        snprintf(g->hud.toast, sizeof(g->hud.toast), "QUALITY   %s", swc_tier_label(g->tier));
        g->hud.toast_left = 2.5f;
    }
    game_step(&g_guest_state, &g->music, in, dt);
    if (g_guest_state.grab_wanted) {
        g_guest_state.grab_wanted = false;
        if (IsWindowFocused())
            mouse_grab(&g_guest_state, &g->grabbed, &g->hud);
    }
    if (g->grabbed && !IsWindowFocused())
        mouse_free(&g_guest_state, &g->grabbed, &g->hud);
    g->time += dt;
    g->hud_time += dt;
    g->hud.toast_left = g->hud.toast_left > dt ? g->hud.toast_left - dt : 0.0f;
}

void swc_session_draw(void) {
    if (!g_guest.active)
        return;
    Guest *g = &g_guest;
    g->hud.renderer = g->renderer;
    g->hud.live = swc_live_layers();
    g->hud.tier = g->tier;
    g->hud.scale = g->renderer == RENDERER_GPU ? swc_gpu_render_scale() : 1.0;
    g->hud.msaa = g->renderer == RENDERER_GPU ? swc_gpu_msaa_samples() : 0;
    game_draw(&g_guest_state, g->time, g->player_flies && !g->ui_hidden, g->hud_time, &g->hud, "menu");
    /* the check counts the frames in which the city really is the picture (a hub screen on top is still one)
     */
    watch_frame(&g->watch, &g->renderer, g->tier, &g->hud);
}

void swc_session_touch_controls(void) {
    if (g_guest.active && g_guest.player_flies)
        touch_setup(&g_guest_state, g_guest.renderer, g_guest.gpu_ready);
}

void swc_session_pause_audio(bool paused) {
    if (g_guest.active)
        music_set_paused(&g_guest.music, paused);
}

void swc_session_set_muted(bool muted) {
    if (g_guest.active)
        music_set_muted(&g_guest.music, muted);
}

bool swc_session_muted(void) {
    return g_guest.active && g_guest.music.muted;
}

bool swc_session_touring(void) {
    return g_guest.active && g_guest_state.touring;
}

bool swc_session_grabbed(void) {
    return g_guest.active && g_guest.grabbed;
}

void swc_session_mouse_free(void) {
    if (g_guest.active && g_guest.grabbed)
        mouse_free(&g_guest_state, &g_guest.grabbed, &g_guest.hud);
}

/* The hub finds this symbol through the generated registry. The name MUST be game_<id>_def. */
const GameDef game_synthwave_city_def = {"synthwave_city",
                                         "Synthwave City",
                                         "Fly through an endless neon megacity at sunset",
                                         "WASD QE fly - click grabs mouse - Space tour - 1-6 views",
                                         90,
                                         play};
