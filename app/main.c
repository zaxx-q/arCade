/* arCade entry point: parses the command line, then runs the screen state machine. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "arcade/assets.h"
#include "arcade/gfx.h"
#include "arcade/state.h"
#include "online.h"
#include "arcade/str.h"
#include "arcade/version.h"

/* Menu order: lower GameDef.order first, ties broken by id (insertion sort on a pointer array).
 * Copies the (up to `cap`) games of `src` into `dst` sorted that way and returns how many. */
static int sort_games(const GameDef *const *src, int n, const GameDef **dst, int cap) {
    int count = 0;
    for (int i = 0; i < n && count < cap; i++)
        dst[count++] = src[i];
    for (int i = 1; i < count; i++) {
        const GameDef *key = dst[i];
        int j = i - 1;
        while (j >= 0 && (dst[j]->order > key->order ||
                          (dst[j]->order == key->order && strcmp(dst[j]->id, key->id) > 0))) {
            dst[j + 1] = dst[j];
            j--;
        }
        dst[j + 1] = key;
    }
    return count;
}

/* The menu starts with the games from games/. Games parked in deferred/ (none, normally: every game lives in
 * games/) wait in app->deferred until `--all` appends them. With nothing parked there is nothing to wait
 * for: the menu already lists every game from the start. */
void app_sort_games(AppState *app) {
    app->game_count =
        sort_games(g_arcade_games, g_arcade_game_count, app->games, (int)ARC_ARRAY_LEN(app->games));
    app->listed_count = app->game_count;
    app->deferred_count = sort_games(g_arcade_deferred, g_arcade_deferred_count, app->deferred,
                                     (int)ARC_ARRAY_LEN(app->deferred));
    app->archive_open = false;
    if (app->deferred_count == 0)
        app_open_archive(app); /* nothing is hidden: the whole list is open from the start */
}

/* Opens the archive: the deferred games join the end of the menu (and of the leaderboard tabs). */
void app_open_archive(AppState *app) {
    if (app->archive_open)
        return;
    for (int i = 0; i < app->deferred_count && app->game_count < (int)ARC_ARRAY_LEN(app->games); i++)
        app->games[app->game_count++] = app->deferred[i];
    app->archive_open = true;
}

int app_all_games(const AppState *app, const GameDef **out, int cap) {
    int n = 0;
    for (int i = 0; i < app->listed_count && n < cap; i++)
        out[n++] = app->games[i];
    for (int i = 0; i < app->deferred_count && n < cap; i++)
        out[n++] = app->deferred[i];
    return n;
}

/* Scores are saved next to the executable (on Android: in the app's private folder) unless --data-dir says
 * otherwise. The assets are compiled into the executable, so assets_dir stays "" (= use the built-in copy)
 * unless --assets-dir names a folder to read from. */
static void resolve_dirs(const CliOptions *opt, char *data_dir, size_t dn, char *assets_dir, size_t an) {
    arc_strlcpy(data_dir, opt->data_dir[0] ? opt->data_dir : arcade_default_data_dir(), dn);
    arc_strlcpy(assets_dir, opt->assets_dir, an);
}

/* --licenses: a release is one single file, so the license texts travel inside it (the OFL asks that its text
 * accompanies the fonts). */
static int print_licenses(void) {
    static const char *const files[] = {"LICENSE", "THIRD_PARTY_NOTICES.md", "fonts/OFL.txt",
                                        "gritty_golf/font/OFL-Silkscreen.txt"};
    for (size_t i = 0; i < ARC_ARRAY_LEN(files); i++) {
        ArcAsset a = arc_asset_load("", files[i]);
        if (a.data == NULL) {
            fprintf(stderr, "error: %s is not built into this executable\n", files[i]);
            return 1;
        }
        printf("%s===== %s =====\n\n", i == 0 ? "" : "\n\n", files[i]);
        fwrite(a.data, 1, a.size, stdout);
        arc_asset_release(&a);
    }
    return 0;
}

/* --list shows the games on the hub menu; --all adds the deferred ones, marked as such. */
static int list_games(bool include_deferred) {
    static AppState app;
    app_sort_games(&app);
    for (int i = 0; i < app.listed_count; i++) {
        const GameDef *g = app.games[i];
        printf("%-14s %-22s %s\n", g->id, g->title, g->tagline);
    }
    if (include_deferred)
        for (int i = 0; i < app.deferred_count; i++) {
            const GameDef *g = app.deferred[i];
            printf("%-14s %-22s %s  [deferred]\n", g->id, g->title, g->tagline);
        }
    if (include_deferred && app.deferred_count > 0)
        printf("%d game(s), %d of them deferred\n", app.listed_count + app.deferred_count,
               app.deferred_count);
    else
        printf("%d game(s)\n", app.listed_count);
    return 0;
}

int main(int argc, char **argv) {
    CliOptions opt;
    if (!cli_parse(argc, argv, &opt)) {
        fprintf(stderr, "error: %s\n\n%s", opt.error, cli_usage());
        return 2;
    }
    if (opt.show_help) {
        fputs(cli_usage(), stdout);
        return 0;
    }
    if (opt.show_version) {
        printf("arCade %s (raylib %s)\n", ARCADE_VERSION_STRING, ARCADE_RAYLIB_TAG_STRING);
        return 0;
    }
    if (opt.show_licenses)
        return print_licenses();
    if (opt.list_games)
        return list_games(opt.show_all);

    static AppState app; /* static: contains the ~190 KB leaderboard and the online client */
    memset(&app, 0, sizeof(app));
    resolve_dirs(&opt, app.data_dir, sizeof(app.data_dir), app.assets_dir, sizeof(app.assets_dir));
    if (opt.smoke)
        return smoke_run(&opt, app.data_dir, app.assets_dir);

    arc_data_path(app.data_dir, "scores.txt", app.scores_path, sizeof(app.scores_path));
    lb_load(&app.lb, app.scores_path); /* a missing file just means "no scores yet" */
    online_init(&app);                 /* the online leaderboard: on by default, after the first-run notice */
    /* app.player stays empty: the name screen is the first one and does not accept an empty name, so nobody
     * plays under a default one */
    app_sort_games(&app);

    arcade_gfx_init_sized(false, app.assets_dir, opt.width, opt.height, opt.fullscreen);
    if (!IsWindowReady()) {
        fprintf(stderr, "error: could not open the game window\n");
        return 1;
    }
    backdrop_init((unsigned)time(NULL));
    if (opt.show_all) /* --all: games parked in deferred/ (if any) are on the menu from the start */
        app_open_archive(&app);

    if (online_first_run(&app)) /* on by default: tell the player what is shared, before anything is sent */
        screen_online_first_run(&app);

    Screen s = SCR_NAME;
    while (s != SCR_QUIT && !arcade_quit_requested()) {
        switch (s) {
        case SCR_NAME:
            s = screen_name(&app);
            break;
        case SCR_MENU:
            s = screen_menu(&app);
            break;
        case SCR_LAUNCH:
            s = screen_launch(&app);
            break;
        case SCR_RESULT:
            s = screen_result(&app);
            break;
        case SCR_LEADERBOARD:
            s = screen_leaderboard(&app);
            break;
        case SCR_QUIT:
            break;
        }
    }
    online_shutdown(&app);
    backdrop_shutdown();
    arcade_gfx_shutdown();
    return 0;
}
