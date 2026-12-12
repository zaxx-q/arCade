/* Gritty Golf - PURE game logic adapter (no raylib, no drawing, no keyboard). Owner: zaxx-q (upstream author)
 *
 * The rules (physics, levels, save files) live in the vendored engine `gg/` (see gg/VENDORED.md).
 * This file only does four things: translate ArcadeInput into the engine's Input, step the engine,
 * load/save the player profile, and expose the arCade score. Everything is deterministic: the same
 * ArcadeInput sequence always gives the same result. */
#ifndef GRITTY_GOLF_LOGIC_H
#define GRITTY_GOLF_LOGIC_H

#include "arcade/common.h"
#include "arcade/input.h"
#include "arcade/mathx.h" /* Vec2: the engine reuses arCade's (see GG_VEC2_FROM_ARCADE in CMakeLists.txt) */
#include "gg/game.h"      /* the vendored engine: Game, Input, SaveData, ... */

/* ---- Where the 256x256 game canvas sits on the 1280x720 screen ----
 * Only whole-number scales keep the pixel art sharp, and 3x (768 px) would not fit in 720 px, so: 2x. */
#define GG_VIEW_SCALE 2
#define GG_VIEW_SIZE (VIRTUAL_SIZE * GG_VIEW_SCALE) /* 512 */
#define GG_VIEW_X ((ARC_SCREEN_W - GG_VIEW_SIZE) / 2)
#define GG_VIEW_Y ((ARC_SCREEN_H - GG_VIEW_SIZE) / 2)

/* ---- Clickable rectangles: ONE function per rectangle, used by drawing AND by clicking ----
 * (so what you see is exactly what you can click). Canvas rectangles are in 256x256 canvas pixels,
 * panel buttons are in screen pixels. */
typedef struct gritty_golf_Rect {
    float x, y, w, h;
} gritty_golf_Rect;

typedef enum gritty_golf_PanelButton {
    GG_BTN_STAGES, /* open / close the stage select dialog (same as the L key)   */
    GG_BTN_RESTART,
    GG_BTN_ASSIST,
    GG_BTN_COUNT
} gritty_golf_PanelButton;

gritty_golf_Rect gritty_golf_rect_stage_button(void);  /* canvas: the small "stages" icon        */
gritty_golf_Rect gritty_golf_rect_retry_button(void);  /* canvas: the small "retry" icon         */
gritty_golf_Rect gritty_golf_rect_dialog(void);        /* canvas: the stage select window        */
gritty_golf_Rect gritty_golf_rect_close(void);         /* canvas: the X of the stage select      */
gritty_golf_Rect gritty_golf_rect_stage_cell(int i);   /* canvas: level button i (0..24)         */
gritty_golf_Rect gritty_golf_rect_panel_button(int i); /* screen: button i of the right-hand panel */

Vec2 gritty_golf_to_canvas(float screen_x, float screen_y); /* screen pixels -> canvas pixels       */
bool gritty_golf_in_rect(gritty_golf_Rect r, Vec2 p);
bool gritty_golf_in_canvas(Vec2 canvas_point);

/* ---- State ---- */
typedef struct gritty_golf_State {
    Game game;            /* the engine's controller: level, ball, save data, screens (owns a heap Level) */
    unsigned seed;        /* kept for the contract; the engine has no randomness, so it never changes play */
    bool ready;           /* game.level is allocated: call gritty_golf_shutdown() exactly once            */
    bool finished;        /* the player left from the ending screen (every other way out is the loop's)    */
    int sent_score;       /* the best score already handed to the hub (see gritty_golf_score_to_send)     */
    bool mute_toggled;    /* set when M was pressed; the front-end reads and clears it                    */
    int frames;           /* steps taken                                                                  */
    int quiet_frames;     /* frames since the last typed key: debounces OS key repeat                     */
    char state_path[512]; /* the shared state file; "" = never write a file (tests, headless smoke runs) */
    char profile_key[32]; /* this player's key in the state file ("andi_putra")                          */
    SaveData stored;      /* the profile as the state file has it: a difference means "save again"       */
    int retry_frame;      /* after a failed write: the first frame that may try again                    */
} gritty_golf_State;

/* A fresh in-memory game on level 0 with a blank "Player" profile. No file is read or written. */
void gritty_golf_init(gritty_golf_State *s, unsigned seed);
/* Frees the heap level and flushes pending progress to the state file when a path is set. */
void gritty_golf_shutdown(gritty_golf_State *s);

/* Loads (or creates) this player's profile, a line of `<data_dir>/state.txt` (owner "gritty_golf"), and
 * continues at the first level not yet cleared. A profile of the older layout (`gritty_save_<player>.dat`
 * and its `.sent`) is moved into the state file the first time, and deleted once the line reads back the
 * same; an old file that is damaged is renamed to *.bad. A damaged line starts a fresh profile (the first
 * save of that player replaces it). data_dir NULL or "" keeps the profile in memory. Returns what happened
 * to the saved profile (SAVE_NOT_FOUND = new player, SAVE_CORRUPT = it was damaged). */
SaveResult gritty_golf_open_profile(gritty_golf_State *s, const char *player, const char *data_dir);

/* One fixed step (ARC_DT = 1/60 s = one engine tick). `dt` is accepted for the contract: the engine always
 * advances exactly one tick. After gritty_golf_is_over() further calls do nothing. The step that clears a
 * level (or improves a best) also saves the profile, like the engine's own autosave did. */
void gritty_golf_step(gritty_golf_State *s, const ArcadeInput *in, float dt);
bool gritty_golf_is_over(const gritty_golf_State *s);
/* Engine score of the player's profile: 1000 per cleared level - 40 per best stroke - 2 per best second,
 * never below 0. Higher is better; it only grows when the player clears levels or improves a best. */
int gritty_golf_score(const gritty_golf_State *s);

/* The score the hub should record when the player leaves NOW, whichever way they leave (Esc, a phone's Back,
 * the ending screen): the profile's score when it is above the best one already handed over, else 0 (nothing
 * new to record: a visit that cleared nothing and improved nothing leaves no row). The profile is saved as it
 * grows (gritty_golf_step), so this is the only thing that has to happen when the player goes. The hand-over
 * is remembered in the profile's line of the state file, so a score is recorded once even if the app was
 * killed before the player got back to the hub: it goes in at the next visit. */
int gritty_golf_score_to_send(const gritty_golf_State *s);
/* The hub took that score: remember it (in memory, and in the state file when there is a profile). */
void gritty_golf_mark_sent(gritty_golf_State *s);
void gritty_golf_show_splash(gritty_golf_State *s); /* interactive runs only: the 1.8 s title card */

#endif
