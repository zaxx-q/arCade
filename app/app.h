/* Hub-internal declarations shared by main.c, screens.c, backdrop.c and smoke.c. */
#ifndef ARCADE_APP_H
#define ARCADE_APP_H

#include "arcade/cli.h"
#include "arcade/game.h"
#include "arcade/input.h"
#include "arcade/lbnet.h"
#include "arcade/leaderboard.h"
#include "arcade/sandbox.h"

typedef enum Screen { SCR_NAME, SCR_MENU, SCR_LAUNCH, SCR_RESULT, SCR_LEADERBOARD, SCR_QUIT } Screen;

typedef struct AppState {
    char player[LB_NAME_LEN];
    char data_dir[512];
    char assets_dir[512];
    char scores_path[600];
    Leaderboard lb;
    const GameDef *games[64]; /* menu rows: games/ sorted by order then id, then (archive open) deferred/ */
    int game_count;           /* rows currently on the menu */
    int listed_count;         /* how many leading rows come from games/; the rest are the archive */
    const GameDef *deferred[64]; /* games parked in deferred/ (normally none), sorted the same way */
    int deferred_count;
    bool archive_open;        /* parked games are on the menu: --all, or there are none to wait for */
    float tub_toast;          /* seconds left of the "tub full" message */
    int selected;             /* menu selection */
    const GameDef *launch;    /* game to start in SCR_LAUNCH */
    const GameDef *last_game; /* shown by SCR_RESULT */
    GameResult last_result;
    char last_board[GAME_BOARD_LEN]; /* high-score table of the last result ("" = the game has one table) */
    int last_rank; /* 1-based place of the player's best score among the players of the table (its board, or
                      the game), 0 if the run did not make it */
    int last_best; /* that best score: higher than last_result.score after a worse run */
    bool last_improved; /* the last result is a new personal best in its table */
    unsigned launch_counter;
    LbnClient lbn;         /* the online leaderboard: outbox, cache, retries (about 26 KB) */
    bool online_ready;     /* this build can reach a server (libcurl found, address accepted) */
    bool online_first_run; /* online scores are on by default: the player has not been told yet */
    char state_path[600];  /* state.txt: everything the hub and the games remember but the scores */
} AppState;

/* main.c */
void app_sort_games(AppState *app);   /* fills games[] from games/ and deferred[] from deferred/; the archive
                                         is open at once when deferred/ holds nothing */
void app_open_archive(AppState *app); /* appends the deferred games to the menu; safe to call twice */
/* Every registered game, listed first and then deferred (smoke runs and --list --all). Returns how many. */
int app_all_games(const AppState *app, const GameDef **out, int cap);

/* screens.c */
Screen screen_name(AppState *app);
Screen screen_menu(AppState *app);
Screen screen_launch(AppState *app);
Screen screen_result(AppState *app);
Screen screen_leaderboard(AppState *app);
void screen_online_first_run(AppState *app); /* once, before the first screen, if online_first_run() */

typedef enum ScreenPreview {
    PREVIEW_NAME,         /* the first start ever: an empty field, a name is required */
    PREVIEW_NAME_BACK,    /* a later start: the field holds the name of last time */
    PREVIEW_MENU,         /* every game is listed from the start (top of the list) */
    PREVIEW_MENU_SANDBOX, /* the same menu on the sand backdrop, with the tub */
    PREVIEW_TUB_FULL,     /* the sand backdrop a moment after the tub was filled: fireworks and the message */
    PREVIEW_PARKED, /* the last games shown as parked in deferred/ (--all): the divider, top of the list */
    PREVIEW_PARKED_END, /* ... scrolled to the last game */
    PREVIEW_RESULT,
    PREVIEW_LEADERBOARD,
    PREVIEW_LEADERBOARD_BOARD, /* a game's tab on one of its boards (needs scores saved under boards) */
    PREVIEW_LEADERBOARD_YOU,   /* a long board: the current player's row is pinned under the visible ones */
    PREVIEW_LEADERBOARD_OPEN,  /* what L opens with online scores on: the Online tab, on the selected game */
    PREVIEW_ONLINE_OFF,     /* the Online tab before the player turned it on: what is sent, and the choice */
    PREVIEW_ONLINE_TABLE,   /* the Online tab with a table from the server */
    PREVIEW_ONLINE_OFFLINE, /* the Online tab while the server cannot be reached: cached table, waiting scores
                             */
    PREVIEW_ONLINE_FIRST_RUN, /* the one-time notice that online scores are on, before anything is sent */
    PREVIEW_FLY,              /* menu hidden: the player flies the city */
    PREVIEW_COUNT
} ScreenPreview;
const char *screens_preview_name(int which);
/* Draws one hub screen with the state in `app` (inside an already begun frame). */
void screens_draw_preview(AppState *app, int which, float t);

/* backdrop.c: the live scene drawn behind the hub screens. Two scenes share the slot:
 *   BACKDROP_CITY    the whole Synthwave City game (a guest session, see games/synthwave_city): a drone
 * tour flies it behind the menu, and the player can take the camera and play it. The default.
 *   BACKDROP_SANDBOX the falling-sand toy, with the tub: fill it and fireworks go off.
 * Only the scene that is shown runs; the other one waits where it was. */
typedef enum BackdropMode { BACKDROP_CITY, BACKDROP_SANDBOX } BackdropMode;

void backdrop_init(unsigned seed); /* builds both scenes; starts in the city */
void backdrop_shutdown(void);
void backdrop_set_mode(BackdropMode mode);
BackdropMode backdrop_mode(void);
/* One step of the scene behind a screen. The mouse and the paint flags only matter for the sand. */
void backdrop_update(bool paint_sand, bool paint_water, int mouse_x, int mouse_y);
void backdrop_draw(float alpha); /* alpha < 1 dims the scene towards the hub's dark background */

/* City only. The menu hides and the player flies: the camera is theirs and the game's HUD is shown. */
void backdrop_set_flying(bool flying);    /* false hands the camera back to the drone tour */
void backdrop_fly(const ArcadeInput *in); /* one step with the player's input, instead of backdrop_update */
void backdrop_touch_controls(void);     /* touch screen: the controls the city is flown with (every frame) */
void backdrop_pause_audio(bool paused); /* silence the city's soundtrack while another game plays */
void backdrop_toggle_mute(void);
bool backdrop_city_touring(void);    /* the drone has the camera (smoke test) */
bool backdrop_city_grabbed(void);    /* the mouse is grabbed (pointer lock) */
void backdrop_city_mouse_free(void); /* free a grabbed mouse */

/* Sand only: the tub (core/vault). These work on the sand scene whichever scene is shown. */
bool backdrop_tub_open(void);            /* it was filled and is draining now; it closes again by itself */
float backdrop_tub_progress(void);       /* 0..1, how close the tub is to being full */
int backdrop_tub_fills(void);            /* how many times it was filled in this run of the hub */
bool backdrop_tub_take_filled(void);     /* true once per fill: the menu answers with its message */
int backdrop_tub_sparks(void);           /* fireworks sparks alive (smoke test) */
void backdrop_tub_mouth(int *x, int *y); /* screen position just above the tub's open top (smoke test) */
/* Draws the tub's outline, gauge and caption on top of the sand (menu only). */
void backdrop_tub_draw(float t);

/* smoke.c */
int smoke_run(const CliOptions *opt, const char *data_dir, const char *assets_dir);

#endif
