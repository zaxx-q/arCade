#include "gritty_golf_logic.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "arcade/state.h"
#include "arcade/str.h"
#include "gg/save.h"
#include "gg/util.h"

/* A typed key only counts when nothing was typed during the last few frames. Holding a key makes the OS
 * repeat it every ~2 frames after a short delay; this keeps "hold P" from flickering the aim assist. */
#define TYPED_QUIET_FRAMES 6

/* ================================================================== *
 *  Layout (pure numbers, no drawing)
 * ================================================================== */
gritty_golf_Rect gritty_golf_rect_stage_button(void) {
    gritty_golf_Rect r = {185.0f, 220.0f, 26.0f, 24.0f};
    return r;
}

gritty_golf_Rect gritty_golf_rect_retry_button(void) {
    gritty_golf_Rect r = {216.0f, 220.0f, 27.0f, 24.0f};
    return r;
}

gritty_golf_Rect gritty_golf_rect_dialog(void) {
    gritty_golf_Rect r = {32.0f, 32.0f, 192.0f, 192.0f};
    return r;
}

gritty_golf_Rect gritty_golf_rect_close(void) {
    gritty_golf_Rect r = {202.0f, 36.0f, 16.0f, 16.0f};
    return r;
}

/* 25 level buttons in a 5 x 5 grid: index i -> column i % 5, row i / 5 */
gritty_golf_Rect gritty_golf_rect_stage_cell(int i) {
    const float w = 28.0f, h = 22.0f, pitch_x = 34.0f, pitch_y = 29.0f;
    float x0 = 128.0f - (4.0f * pitch_x + w) * 0.5f;
    float y0 = 66.0f;
    gritty_golf_Rect r;
    r.x = x0 + (float)(i % 5) * pitch_x;
    r.y = y0 + (float)(i / 5) * pitch_y;
    r.w = w;
    r.h = h;
    return r;
}

/* The right-hand side panel holds four big buttons stacked under its statistics. */
gritty_golf_Rect gritty_golf_rect_panel_button(int i) {
    gritty_golf_Rect r = {936.0f, 360.0f + 56.0f * (float)i, 296.0f, 44.0f};
    return r;
}

Vec2 gritty_golf_to_canvas(float screen_x, float screen_y) {
    return vec2((screen_x - (float)GG_VIEW_X) / (float)GG_VIEW_SCALE,
                (screen_y - (float)GG_VIEW_Y) / (float)GG_VIEW_SCALE);
}

bool gritty_golf_in_rect(gritty_golf_Rect r, Vec2 p) {
    return arc_point_in_rect(p, r.x, r.y, r.w, r.h);
}

bool gritty_golf_in_canvas(Vec2 p) {
    return p.x >= 0.0f && p.y >= 0.0f && p.x < (float)VIRTUAL_SIZE && p.y < (float)VIRTUAL_SIZE;
}

/* ================================================================== *
 *  Life cycle
 * ================================================================== */
void gritty_golf_init(gritty_golf_State *s, unsigned seed) {
    memset(s, 0, sizeof(*s));
    s->seed = seed;
    s->quiet_frames = TYPED_QUIET_FRAMES; /* the very first key press must count */

    Settings settings;
    Settings_Default(&settings);
    SaveData save;
    Save_Init(&save, "Player");
    /* An empty save path tells the engine never to touch the disk (see gg/VENDORED.md, patch 2). */
    s->ready = Game_Init(&s->game, &settings, &save, "", 0, false);
}

/* ================================================================== *
 *  Saved profiles: the "gritty_golf" lines of the state file, one per player
 *
 *      gritty_golf|<key>|<sent>|<hex>
 *
 *  key   the player's name as the old file names had it: lower case letters and digits, every other
 *        character '_' ("Andi Putra" -> "andi_putra"), so the same players share a profile as before
 *  sent  the best score already handed to the hub (a whole number)
 *  hex   the 244 bytes of the engine's SaveData (the very bytes the old gritty_save_<key>.dat held, checksum
 *        included), two hex digits each. Never edited by hand: the checksum notices if somebody does.
 * ================================================================== */
#define GG_STATE_OWNER "gritty_golf"
#define GG_PROFILES_MAX 64 /* players remembered (the oldest is forgotten: the file stays small)  */
#define GG_KEY_MAX 32      /* with the final '\0' (PLAYER_NAME_MAX is 24)                          */
#define GG_SENT_DIGITS 9   /* the most digits of a stored score: far above 25 levels x 1000 points */
#define GG_HEX_LEN (sizeof(SaveData) * 2)
#define GG_LEGACY_PREFIX "gritty_save_"
#define GG_RETRY_FRAMES 300 /* a write that failed is tried again after 5 s, not 60 times a second   */

/* "Andi Putra" -> "andi_putra": what Save_PathFor puts between "gritty_save_" and ".dat". */
static void profile_key(const char *player, char *key, size_t size) {
    char file[128];
    Save_PathFor(player != NULL ? player : "Player", file, sizeof(file));
    size_t prefix = strlen(GG_LEGACY_PREFIX);
    size_t len = strlen(file);
    const char *safe = file + prefix;
    size_t n = len > prefix + 4 ? len - prefix - 4 : 0; /* without ".dat" */
    if (n == 0) {
        arc_strlcpy(key, "_", size); /* an empty name still needs a key */
        return;
    }
    if (n >= size)
        n = size - 1;
    memcpy(key, safe, n);
    key[n] = '\0';
}

static bool same_progress(const SaveData *a, const SaveData *b) {
    return memcmp(a, b, offsetof(SaveData, checksum)) == 0; /* every byte before the checksum */
}

/* Has the player got something to save that the state file does not have? Only the levels count here: the
 * playing time moves every second and is saved with the next level or when the game closes. */
static bool progress_changed(const SaveData *now, const SaveData *stored) {
    return now->cleared_mask != stored->cleared_mask ||
           memcmp(now->best_strokes, stored->best_strokes, sizeof(now->best_strokes)) != 0 ||
           memcmp(now->best_time, stored->best_time, sizeof(now->best_time)) != 0;
}

static void hex_put(char *out, const void *data, size_t n) {
    static const char digit[] = "0123456789abcdef";
    const unsigned char *b = data;
    for (size_t i = 0; i < n; i++) {
        out[2 * i] = digit[b[i] >> 4];
        out[2 * i + 1] = digit[b[i] & 15];
    }
}

static int hex_value(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Exactly 2 * n hex digits and nothing after them, else false. */
static bool hex_get(const char *in, void *data, size_t n) {
    unsigned char *b = data;
    for (size_t i = 0; i < n; i++) {
        int hi = hex_value(in[2 * i]);
        int lo = hi < 0 ? -1 : hex_value(in[2 * i + 1]); /* never read past a terminator */
        if (hi < 0 || lo < 0)
            return false;
        b[i] = (unsigned char)(hi * 16 + lo);
    }
    return in[2 * n] == '\0';
}

/* The text of the profile's line (after "gritty_golf|"). The checksum is set here, so whatever the engine
 * holds in memory is written with a checksum that matches it. */
static void encode_line(char *line, size_t size, const char *key, int sent, const SaveData *save) {
    SaveData copy = *save;
    copy.checksum = Save_Checksum(&copy);
    int head = snprintf(line, size, "%s|%d|", key, sent < 0 ? 0 : sent);
    if (head > 0 && (size_t)head + GG_HEX_LEN < size) {
        hex_put(line + head, &copy, sizeof(copy));
        line[(size_t)head + GG_HEX_LEN] = '\0';
    }
}

/* Does this line belong to `key`? ("key|...") */
static bool line_is_of(const char *text, const char *key) {
    size_t n = strlen(key);
    return strncmp(text, key, n) == 0 && text[n] == '|';
}

/* A line back into a profile, with the checks Save_Load makes on a file: the bytes must be the right size,
 * carry the magic number, the right version and a checksum that matches; then the values are clamped. A
 * line that fails any of it is never used. */
static bool decode_line(const char *text, const char *key, int *sent, SaveData *save) {
    if (!line_is_of(text, key))
        return false;
    const char *p = text + strlen(key) + 1;
    int digits = 0;
    while (p[digits] >= '0' && p[digits] <= '9' && digits <= GG_SENT_DIGITS)
        digits++; /* counted first: a number of more than GG_SENT_DIGITS digits is not ours */
    if (digits == 0 || digits > GG_SENT_DIGITS || p[digits] != '|')
        return false;
    int value = 0;
    for (int i = 0; i < digits; i++)
        value = value * 10 + (p[i] - '0');
    SaveData tmp;
    if (!hex_get(p + digits + 1, &tmp, sizeof(tmp)))
        return false;
    if (tmp.magic != SAVE_MAGIC || tmp.checksum != Save_Checksum(&tmp) || tmp.version != SAVE_VERSION)
        return false;
    tmp.name[PLAYER_NAME_MAX - 1] = '\0';
    tmp.cleared_mask &= (1u << LEVEL_COUNT) - 1u;
    for (int i = 0; i < LEVEL_COUNT; i++) {
        if (tmp.best_strokes[i] < 0)
            tmp.best_strokes[i] = 0;
        if (!(tmp.best_time[i] >= 0.0f)) /* also catches NaN */
            tmp.best_time[i] = 0.0f;
    }
    *sent = value;
    *save = tmp;
    return true;
}

typedef struct FindProfile {
    const char *key;
    bool found;   /* a good line of this player */
    bool damaged; /* a line of this player that cannot be used */
    int sent;
    SaveData save;
} FindProfile;

static void find_profile_line(const char *text, void *user) {
    FindProfile *f = user;
    if (f->found || !line_is_of(text, f->key))
        return;
    if (decode_line(text, f->key, &f->sent, &f->save))
        f->found = true;
    else
        f->damaged = true;
}

/* SAVE_OK: found; SAVE_CORRUPT: there is a line but it is damaged; SAVE_NOT_FOUND: no line (or no file). */
static SaveResult read_profile(const char *state, const char *key, int *sent, SaveData *save) {
    FindProfile f = {key, false, false, 0, {0}};
    arc_state_scan(state, GG_STATE_OWNER, find_profile_line, &f);
    if (f.found) {
        *sent = f.sent;
        *save = f.save;
        return SAVE_OK;
    }
    return f.damaged ? SAVE_CORRUPT : SAVE_NOT_FOUND;
}

/* Writing one profile means rewriting all the lines of the game: the other players' lines are read from
 * the file again while it is written (they are passed on as they are, even those this build cannot read). */
typedef struct StoreProfile {
    const char *state;
    const char *key;
    const char *mine; /* the new text of this player's line */
    int count;        /* lines of the game in the file now */
    bool has_mine;
    int dropped; /* lines already left out at the start (room for a new player) */
    int to_drop;
    bool written; /* this player's line is out */
    ArcStateWriter *w;
    bool ok;
} StoreProfile;

static void count_profile_line(const char *text, void *user) {
    StoreProfile *p = user;
    p->count++;
    if (line_is_of(text, p->key))
        p->has_mine = true;
}

static void pass_profile_line(const char *text, void *user) {
    StoreProfile *p = user;
    if (!p->ok)
        return;
    if (line_is_of(text, p->key)) {
        if (!p->written) /* the first line of the player is replaced where it stood; doubles are dropped */
            p->ok = arc_state_put(p->w, p->mine);
        p->written = true;
    } else if (p->dropped < p->to_drop) {
        p->dropped++; /* the oldest players make room */
    } else {
        p->ok = arc_state_put(p->w, text);
    }
}

static bool emit_profiles(ArcStateWriter *w, void *user) {
    StoreProfile *p = user;
    p->w = w;
    arc_state_scan(p->state, GG_STATE_OWNER, count_profile_line, p);
    p->to_drop = (!p->has_mine && p->count >= GG_PROFILES_MAX) ? p->count - (GG_PROFILES_MAX - 1) : 0;
    p->ok = true;
    arc_state_scan(p->state, GG_STATE_OWNER, pass_profile_line, p);
    if (p->ok && !p->written)
        p->ok = arc_state_put(w, p->mine);
    return p->ok;
}

static bool store_profile(const char *state, const char *key, int sent, const SaveData *save) {
    char line[ARC_STATE_LINE_MAX + 1];
    encode_line(line, sizeof(line), key, sent, save);
    StoreProfile p = {state, key, line, 0, false, 0, 0, false, NULL, true};
    return arc_state_store(state, GG_STATE_OWNER, emit_profiles, &p);
}

/* Save what the engine holds now. On success the state file and `stored` agree again. */
static bool persist(gritty_golf_State *s) {
    if (s->state_path[0] == '\0' || !s->ready)
        return false;
    if (!store_profile(s->state_path, s->profile_key, s->sent_score, &s->game.save))
        return false;
    s->stored = s->game.save;
    return true;
}

void gritty_golf_shutdown(gritty_golf_State *s) {
    if (s->ready) {
        /* the playing time and anything a failed write left behind go to the file now */
        if (s->state_path[0] != '\0' && !same_progress(&s->game.save, &s->stored))
            persist(s);
        Game_Shutdown(&s->game); /* frees the level; the engine writes no file (its save path is "") */
    }
    s->ready = false;
}

/* ---- the files of the layout before the state file ---------------------------------------------------- */
/* The one number kept in `<profile>.sent`; anything else in the file (or no file) is "nothing sent yet". */
static int read_sent_score(const char *path) {
    int value = 0;
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return 0;
    if (fscanf(f, "%d", &value) != 1 || value < 0)
        value = 0;
    fclose(f);
    return value;
}

static bool file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    fclose(f);
    return true;
}

/* Moves this player's old files into the state file. Returns what the old save file was (SAVE_NOT_FOUND:
 * nothing to move, SAVE_CORRUPT or SAVE_BAD_VERSION: it was damaged and is kept as *.bad, like before).
 * On SAVE_OK, *save is the profile; *sent is set whenever the old note of what was handed over is carried
 * over. The old files are deleted only after the state file reads back exactly what they held. When the
 * state file cannot be written the old files stay where they are and their content is still used. */
static SaveResult import_old_profile(const char *state, const char *key, const char *data_dir,
                                     const char *player, int *sent, SaveData *save) {
    char file[128], path[512], sent_path[560];
    Save_PathFor(player, file, sizeof(file));
    arc_data_path(data_dir, file, path, sizeof(path));
    snprintf(sent_path, sizeof(sent_path), "%s.sent", path);

    SaveData old;
    SaveResult result = Save_Load(&old, path);
    if (result == SAVE_CORRUPT || result == SAVE_BAD_VERSION) {
        char bad[560];
        snprintf(bad, sizeof(bad), "%s.bad", path);
        remove(bad);
        rename(path, bad); /* keep the damaged file instead of silently deleting it */
    }
    bool has_sent = file_exists(sent_path);
    if (result != SAVE_OK && !has_sent)
        return result;
    if (result != SAVE_OK)
        Save_Init(&old, player); /* only the note of what was handed over survived: carry that over */

    int old_sent = has_sent ? read_sent_score(sent_path) : 0;
    *sent = old_sent;
    *save = old;
    if (!store_profile(state, key, old_sent, &old))
        return result;
    int back_sent = 0;
    SaveData back;
    if (read_profile(state, key, &back_sent, &back) == SAVE_OK && back_sent == old_sent &&
        same_progress(&back, &old)) {
        remove(path); /* the new line is the same as the old file: the old file is no longer needed */
        remove(sent_path);
    }
    return result;
}

SaveResult gritty_golf_open_profile(gritty_golf_State *s, const char *player, const char *data_dir) {
    char state[512] = "";
    char key[GG_KEY_MAX] = "";
    SaveData save;
    int sent = 0;
    SaveResult result = SAVE_NOT_FOUND;

    if (data_dir != NULL && data_dir[0] != '\0') {
        arc_state_path(data_dir, state, sizeof(state));
        profile_key(player, key, sizeof(key));
        result = read_profile(state, key, &sent, &save);
        if (result == SAVE_NOT_FOUND)
            result = import_old_profile(state, key, data_dir, player, &sent, &save);
    }
    if (result != SAVE_OK)
        Save_Init(&save, player); /* a new player (or a damaged one): `sent` stays what the old files said */
    else
        Str_Copy(save.name, sizeof(save.name), player); /* the name may differ in letter case */

    /* Restart the engine on this profile. Settings (aim assist) carry over from the old game. */
    Settings settings = s->game.settings;
    unsigned seed = s->seed;
    int frames = s->frames;
    gritty_golf_shutdown(s);
    memset(s, 0, sizeof(*s));
    s->seed = seed;
    s->frames = frames;
    s->quiet_frames = TYPED_QUIET_FRAMES;
    arc_strlcpy(s->state_path, state, sizeof(s->state_path));
    arc_strlcpy(s->profile_key, key, sizeof(s->profile_key));
    s->sent_score = sent;
    s->stored = save; /* what the file has: the first difference is the first thing to save */

    int start = Save_FirstUncleared(&save); /* continue where the player stopped */
    if (start >= LEVEL_COUNT)
        start = LEVEL_COUNT - 1; /* everything cleared: show the last level, stage select reaches the rest */
    /* An empty save path: the engine never writes a file, the adapter saves into the state file instead. */
    s->ready = Game_Init(&s->game, &settings, &save, "", start, false);
    return result;
}

void gritty_golf_show_splash(gritty_golf_State *s) {
    if (s->ready)
        s->game.screen = SCREEN_SPLASH;
}

int gritty_golf_score_to_send(const gritty_golf_State *s) {
    int score = gritty_golf_score(s);
    return score > s->sent_score ? score : 0;
}

void gritty_golf_mark_sent(gritty_golf_State *s) {
    int score = gritty_golf_score(s);
    if (score <= s->sent_score)
        return;
    s->sent_score = score;
    persist(s); /* a score that cannot be remembered is sent again next time: better than lost */
}

/* ================================================================== *
 *  Input: ArcadeInput -> engine Input
 * ================================================================== */
static char lower_key(int c) {
    return (char)((c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c);
}

/* The typed key of this frame (lower case) or 0. Updates the debounce counter. */
static char take_key(gritty_golf_State *s, const ArcadeInput *in) {
    char key = 0;
    if (in->typed != 0) {
        if (s->quiet_frames >= TYPED_QUIET_FRAMES)
            key = lower_key(in->typed);
        s->quiet_frames = 0;
    } else if (s->quiet_frames < TYPED_QUIET_FRAMES) {
        s->quiet_frames++;
    }
    return key;
}

/* Which side panel button is under the pointer? -1 for none. */
static int panel_button_at(float screen_x, float screen_y) {
    Vec2 p = vec2(screen_x, screen_y);
    for (int i = 0; i < GG_BTN_COUNT; i++)
        if (gritty_golf_in_rect(gritty_golf_rect_panel_button(i), p))
            return i;
    return -1;
}

/* Fills `out` with what the engine should do this tick. Mirrors the upstream UI_PollInput (gg/ui.c), with
 * the keys arCade can deliver: Space/Enter/click = action, R = restart, L = stages, P = aim assist,
 * M = mute. ESC never reaches the game: the arCade loop uses it to leave to the hub. */
static void translate_input(gritty_golf_State *s, const ArcadeInput *in, Input *out) {
    const Game *g = &s->game;
    char key = take_key(s, in);
    bool click = in->fire_pressed;
    Vec2 m = gritty_golf_to_canvas(in->aim_x, in->aim_y);
    int btn = click ? panel_button_at(in->aim_x, in->aim_y) : -1;

    Input_Clear(out);
    if (key == 'm')
        s->mute_toggled = true;
    if (key == 'p' || btn == GG_BTN_ASSIST)
        out->toggle_assist = true;

    if (g->stage_select_open) {
        if (key == 'l' || btn == GG_BTN_STAGES)
            out->close_stage_select = true;
        if (click && btn < 0) {
            if (gritty_golf_in_rect(gritty_golf_rect_close(), m)) {
                out->close_stage_select = true;
            } else {
                for (int i = 0; i < LEVEL_COUNT; i++) {
                    if (gritty_golf_in_rect(gritty_golf_rect_stage_cell(i), m)) {
                        out->pick_stage = i;
                        break;
                    }
                }
            }
        }
        return; /* the world is paused behind the dialog: game keys are ignored */
    }

    if (key == 'l' || btn == GG_BTN_STAGES)
        out->open_stage_select = true;
    if (key == 'r' || btn == GG_BTN_RESTART)
        out->reset = true;
    if (in->action_pressed)
        out->action = true;
    if (click && btn < 0) {
        if (gritty_golf_in_rect(gritty_golf_rect_stage_button(), m))
            out->open_stage_select = true;
        else if (gritty_golf_in_rect(gritty_golf_rect_retry_button(), m))
            out->reset = true;
        else if (gritty_golf_in_canvas(m))
            out->action = true; /* a click on the canvas is the action; a click on the panels is not */
    }
}

/* ================================================================== *
 *  One step
 * ================================================================== */
void gritty_golf_step(gritty_golf_State *s, const ArcadeInput *in, float dt) {
    (void)dt; /* the engine is fixed-step: one call = one 1/60 s tick, exactly like ARC_DT */
    if (!s->ready || s->finished)
        return;

    Input cmd;
    translate_input(s, in, &cmd);

    /* On the ending screen the upstream "play again" becomes "leave": the run is over and the player goes
     * back to the hub. The engine never sees this action, so it never restarts the campaign by itself. */
    if (s->game.screen == SCREEN_ENDING) {
        if (cmd.action && s->game.tr.phase == TR_NONE)
            s->finished = true; /* the ending screen: the campaign is done, back to the hub */
        cmd.action = false;
    }

    Game_Tick(&s->game, &cmd);
    s->frames++;

    /* A cleared level or a better record goes to the state file in the very step it happens (what the
     * engine's own autosave did). A failed write waits a few seconds instead of trying every frame. */
    if (s->state_path[0] != '\0' && s->frames >= s->retry_frame &&
        progress_changed(&s->game.save, &s->stored) && !persist(s))
        s->retry_frame = s->frames + GG_RETRY_FRAMES;
}

bool gritty_golf_is_over(const gritty_golf_State *s) {
    return s->finished;
}

int gritty_golf_score(const gritty_golf_State *s) {
    return Save_Score(&s->game.save);
}
