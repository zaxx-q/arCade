/* `arCade --smoke <id|all>`: runs games with scripted random input for N frames and exports
 * screenshots. Used by CI (headless build) and handy locally to check that nothing crashes. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "arcade/gfx.h"
#include "arcade/osk.h"
#include "arcade/touch.h"

/* The Online tab and the online line of the result screen, drawn by a client that has no network: it is
 * switched on, "received" two tables earlier (one fresh, one hours old) and was told how the shown run did.
 */
static void sample_online(AppState *app) {
    static const char *const online_names[14] = {"Zul",  "Rina", "Budi",  "Sari", "Tono", "Wati", "Yoga",
                                                 "Dewi", "Eko",  "Fajar", "Gita", "Ana",  "Hadi", "Ivan"};
    lbn_init(&app->lbn, NULL);
    app->online_ready = true;
    app->lbn.enabled = true; /* set directly: lbn_enable() refuses a client without a transport */
    const long long now = (long long)time(NULL);
    static OnlineTable t;
    for (int k = 0; k < 2; k++) {
        memset(&t, 0, sizeof(t));
        snprintf(t.key, sizeof(t.key), "%s", k == 0 ? "different_color" : "loop_lap");
        t.fetched = now - (k == 0 ? 125 : 3 * 3600);
        t.players = k == 0 ? 87 : 40;
        t.count = 14;
        for (int i = 0; i < t.count; i++) { /* Ana is 12th: below the ten rows on screen */
            t.rows[i].rank = i + 1;
            snprintf(t.rows[i].player, sizeof(t.rows[i].player), "%s", online_names[i]);
            t.rows[i].score = (k == 0 ? 380 : 60) - i * (k == 0 ? 17 : 3);
            t.rows[i].stamp = 1700000000LL + i;
        }
        lbn_cache_put(&app->lbn.cache, &t);
    }
    if (app->last_game != NULL) { /* the server's answer to the run on the result screen */
        LbnAck *ack = &app->lbn.ack;
        lb_board_key(ack->table, sizeof(ack->table), app->last_game->id, app->last_board);
        snprintf(ack->player, sizeof(ack->player), "%s", app->player);
        ack->valid = true;
        ack->score = app->last_result.score;
        ack->rank = 3;
        ack->players = 87;
    }
}

/* Renders each hub screen (name, menu, parked games, result, leaderboard) with sample data, so CI and the
 * README screenshots cover the hub UI too. Most of them show the default backdrop (the city); one shows the
 * menu on the sand with the vault, and one shows the menu hidden while the player flies. Returns the number
 * of failed screenshots. */
static int run_hub_previews(const CliOptions *opt, AppState *app, const char *data_dir,
                            const char *assets_dir, int *ran) {
    static const char *const names[] = {"Ana", "Budi", "Citra", "Dewi", "Eko", "Fajar", "Gita"};
    memset(&app->lb, 0, sizeof(app->lb));
    for (int i = 0; i < 9 && app->game_count > 0; i++)
        lb_add(&app->lb, app->games[i % app->game_count]->id, names[i % 7], 3200 - i * 290, 1700000000LL + i);
    /* One game with separate tables (mode / song / difficulty), so the board screens have rows to show. */
    static const char *const boards[] = {"Catch / Satin Panties / normal", "Dodge / Bopeebo / normal",
                                         "Dodge / Bopeebo / hard", "Catch / Bopeebo / normal"};
    for (int b = 0; b < 4; b++) {
        char key[LB_GAME_LEN];
        lb_board_key(key, sizeof(key), "beat_dodge", boards[b]);
        for (int k = 0; k < 4; k++)
            lb_add(&app->lb, key, names[(b + k) % 7], 1650 - b * 120 - k * 210, 1700001000LL + b * 10 + k);
    }
    /* A long board: 14 players, more than the ten rows on screen, and the current player (Ana) is the last of
     * them, so the leaderboard shows her row pinned under the visible ones. */
    static const char *const more[] = {"Hana", "Indra", "Joko", "Kiki", "Lina", "Made", "Nina"};
    char long_key[LB_GAME_LEN];
    lb_board_key(long_key, sizeof(long_key), "beat_dodge", "Dodge / Thorns / easy");
    for (int k = 0; k < 14; k++)
        lb_add(&app->lb, long_key, k < 7 ? names[k] : more[k - 7], 1500 - ((k + 13) % 14) * 90,
               1700002000LL + k);
    snprintf(app->player, sizeof(app->player), "Ana");
    app->selected = app->game_count > 1 ? 1 : 0;
    app->last_game = app->game_count > 0 ? app->games[0] : NULL;
    app->last_result.score = 1280;
    app->last_result.finished = true;
    app->last_rank = 1;
    app->last_best = 1280;
    app->last_improved = true;
    /* the result screen names the table when the game used one */
    snprintf(app->last_board, sizeof(app->last_board), "%s",
             app->last_game != NULL && strcmp(app->last_game->id, "beat_dodge") == 0
                 ? "Dodge / Bopeebo / normal"
                 : "");
    sample_online(app);

    backdrop_init(opt->seed);
    /* 15 s of sand and water, then 15 s of the drone's tour, so the screenshots show settled scenes */
    backdrop_set_mode(BACKDROP_SANDBOX);
    for (int i = 0; i < 900; i++)
        backdrop_update(false, false, 0, 0);
    backdrop_set_mode(BACKDROP_CITY);
    for (int i = 0; i < 900; i++)
        backdrop_update(false, false, 0, 0);
    int failed = 0;
    for (int which = 0; which < PREVIEW_COUNT; which++) {
        if (which == PREVIEW_RESULT && app->last_game == NULL)
            continue;
        backdrop_set_mode(which == PREVIEW_MENU_SANDBOX || which == PREVIEW_TUB_FULL ? BACKDROP_SANDBOX
                                                                                     : BACKDROP_CITY);
        backdrop_set_flying(which == PREVIEW_FLY);
        if (which ==
            PREVIEW_TUB_FULL) { /* a hand holds the right mouse button over the tub until it is full */
            int mx = 0, my = 0, poured = 0;
            backdrop_tub_mouth(&mx, &my);
            while (backdrop_tub_fills() == 0 && poured++ < 900)
                backdrop_update(false, true, mx, my);
            (void)backdrop_tub_take_filled(); /* the preview shows the message, set here */
            app->tub_toast = 3.0f;
        }
        if (which ==
            PREVIEW_PARKED) { /* nothing is parked for real: the last four stand in, for the divider */
            app->listed_count = app->game_count - 4;
            app->deferred_count = 4;
            app->archive_open = true;
        }
        if (which == PREVIEW_PARKED_END)
            app->selected = app->game_count - 1;
        if (which == PREVIEW_RESULT)
            app->selected = 1 < app->game_count ? 1 : 0;
        char shot[600];
        snprintf(shot, sizeof(shot), "%s/%s.png", opt->out_dir, screens_preview_name(which));
        GameContext ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.player = "SMOKE";
        ctx.seed = opt->seed;
        ctx.headless = true;
        /* the sand needs a moment to settle; the city is slow on the CPU rasteriser and one frame is enough
         */
        int preview_frames = which == PREVIEW_MENU_SANDBOX ? 150 : which == PREVIEW_TUB_FULL ? 40 : 60;
        ctx.max_frames = opt->frames < preview_frames ? opt->frames : preview_frames;
        ctx.data_dir = data_dir;
        ctx.assets_dir = assets_dir;
        ctx.screenshot_path = shot;
        arcade_loop_begin(&ctx);
        arcade_flush_input(); /* these are hub screens: with ARCADE_TOUCH_UI=1 they get no game controls */
        float t = 0.0f;
        while (arcade_loop_running()) {
            t += ARC_DT;
            if (which == PREVIEW_FLY) { /* the player holds W: it leaves the tour and flies */
                ArcadeInput in;
                arcade_input_clear(&in);
                in.move_y = -1.0f;
                backdrop_fly(&in);
            } else {
                backdrop_update(false, false, 0, 0);
            }
            arcade_frame_begin();
            screens_draw_preview(app, which, t);
            arcade_frame_end();
        }
        if (which == PREVIEW_PARKED_END) { /* back to the real list for the screens that follow */
            app->listed_count = app->game_count;
            app->deferred_count = 0;
            app->selected = 1 < app->game_count ? 1 : 0;
        }
        bool ok = arcade_screenshot_ok();
        printf("SMOKE %-14s frames<=%d screenshot=%s -> %s\n", screens_preview_name(which), ctx.max_frames,
               shot, ok ? "OK" : "FAIL");
        if (!ok)
            failed++;
        (*ran)++;
    }
    backdrop_shutdown();
    return failed;
}

/* End-to-end check of the tub, with the real scene: (1) nobody touches the hub for a long time and the tub
 * must stay empty (the ambient sand and water never fill it by accident); (2) a player holding the right
 * mouse button over it fills it within a few seconds, and that sets off the fireworks and the message (once);
 * (3) left alone it drains, is swept and closes again; (4) it can be filled a second time. Returns 1 if a
 * check failed. */
static int run_tub_check(const CliOptions *opt, int *ran) {
    backdrop_init(opt->seed);
    backdrop_set_mode(BACKDROP_SANDBOX); /* the tub is part of the sand scene */
    for (int i = 0; i < 6000; i++)       /* 100 seconds of an idle hub */
        backdrop_update(false, false, 0, 0);
    bool idle_ok = backdrop_tub_fills() == 0 && backdrop_tub_progress() < 0.2f && !backdrop_tub_take_filled();

    int mx = 0, my = 0;
    backdrop_tub_mouth(&mx, &my);
    int frames = 0;
    while (frames < 600 && backdrop_tub_fills() == 0) {
        backdrop_update(false, true, mx, my); /* right mouse button held above the tub */
        frames++;
    }
    bool pour_ok = backdrop_tub_fills() == 1 && backdrop_tub_open();
    bool event_ok = backdrop_tub_take_filled() && !backdrop_tub_take_filled(); /* once per fill */
    bool sparks_ok = backdrop_tub_sparks() > 0;

    for (int i = 0; i < 700; i++) /* hands off: it drains, is swept, closes */
        backdrop_update(false, false, 0, 0);
    bool closes_ok = !backdrop_tub_open() && backdrop_tub_progress() < 0.2f && backdrop_tub_sparks() == 0;

    int again = 0;
    while (again < 600 && backdrop_tub_fills() < 2) {
        backdrop_update(false, true, mx, my);
        again++;
    }
    bool twice_ok = backdrop_tub_fills() == 2 && backdrop_tub_take_filled();
    backdrop_shutdown();
    bool ok = idle_ok && pour_ok && event_ok && sparks_ok && closes_ok && twice_ok;
    printf(
        "SMOKE %-14s idle 6000 frames stays empty=%s, pouring fills it after %d frames=%s, message once=%s, "
        "fireworks=%s, closes again=%s, fills a second time=%s -> %s\n",
        "hub_tub", idle_ok ? "yes" : "NO", frames, pour_ok ? "yes" : "NO", event_ok ? "yes" : "NO",
        sparks_ok ? "yes" : "NO", closes_ok ? "yes" : "NO", twice_ok ? "yes" : "NO", ok ? "OK" : "FAIL");
    (*ran)++;
    return ok ? 0 : 1;
}

/* End-to-end check of who holds the city's camera, through the same calls the menu makes: (1) an idle hub
 * keeps the drone flying for a long time; (2) a player who takes the camera and holds W leaves the tour; (3)
 * giving the camera back (Esc) puts the drone in charge again; (4) the same when the backdrop is switched to
 * the sand and back while flying; (5) the menu lists Synthwave City too, so it can be started on its own
 * while the backdrop's copy exists: afterwards the backdrop must still draw (the two share the renderer's
 * textures). Returns 1 if a check failed. */
static int run_city_check(const CliOptions *opt, AppState *app, const char *data_dir, const char *assets_dir,
                          int *ran) {
    backdrop_init(opt->seed);
    ArcadeInput in;
    arcade_input_clear(&in);

    for (int i = 0; i < 3600; i++) /* a minute of an idle hub */
        backdrop_update(false, false, 0, 0);
    bool idle_ok = backdrop_city_touring();

    backdrop_set_flying(true);
    in.move_y = -1.0f;
    for (int i = 0; i < 30; i++)
        backdrop_fly(&in);
    bool flies_ok = !backdrop_city_touring();

    backdrop_set_flying(false); /* Esc */
    backdrop_update(false, false, 0, 0);
    bool back_ok = backdrop_city_touring();

    backdrop_set_flying(true);
    for (int i = 0; i < 30; i++)
        backdrop_fly(&in);
    bool again_ok = !backdrop_city_touring();
    backdrop_set_mode(BACKDROP_SANDBOX); /* the button, while flying: the camera must come back too */
    backdrop_set_mode(BACKDROP_CITY);
    backdrop_update(false, false, 0, 0);
    bool switch_ok = backdrop_city_touring();

    bool shared_ok = false;
    const GameDef *all[128];
    int all_count = app_all_games(app, all, (int)ARC_ARRAY_LEN(all));
    for (int i = 0; i < all_count; i++) {
        if (strcmp(all[i]->id, "synthwave_city") != 0)
            continue;
        GameContext ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.player = "SMOKE";
        ctx.seed = opt->seed;
        ctx.headless = true;
        ctx.max_frames = 10;
        ctx.data_dir = data_dir;
        ctx.assets_dir = assets_dir;
        (void)all[i]->play(&ctx); /* its own copy of the game runs on top of the backdrop's */
        char shot[600];
        snprintf(shot, sizeof(shot), "%s/hub_city_after_game.png", opt->out_dir);
        ctx.max_frames = 1;
        ctx.screenshot_path = shot;
        arcade_loop_begin(&ctx);
        while (
            arcade_loop_running()) { /* one frame of the backdrop: a flat frame means its textures are gone */
            arcade_frame_begin();
            backdrop_draw(1.0f);
            arcade_frame_end();
        }
        shared_ok = arcade_screenshot_ok();
    }
    backdrop_shutdown();

    bool ok = idle_ok && flies_ok && back_ok && again_ok && switch_ok && shared_ok;
    printf("SMOKE %-14s idle keeps the tour=%s, W takes the camera=%s, Esc gives it back=%s, "
           "taken again=%s, sandbox round trip gives it back=%s, still draws after the game ran=%s -> %s\n",
           "hub_city", idle_ok ? "yes" : "NO", flies_ok ? "yes" : "NO", back_ok ? "yes" : "NO",
           again_ok ? "yes" : "NO", switch_ok ? "yes" : "NO", shared_ok ? "yes" : "NO", ok ? "OK" : "FAIL");
    (*ran)++;
    return ok ? 0 : 1;
}

/* ---- touch screens ----------------------------------------------------------------------------------------
 * The rules of the virtual controls and of the on-screen keyboard are unit-tested (tests/test_touch.c,
 * test_osk.c). This checks what only the real front-end can: that fingers reach them through the same calls
 * the hub and the games make, with scripted fingers numbered like a phone numbers them. */

#define TOUCH_MAX_CHECKS 96
static const char *g_check_name[TOUCH_MAX_CHECKS];
static bool g_check_ok[TOUCH_MAX_CHECKS];
static int g_check_n;

static void expect(const char *name, bool ok) {
    if (g_check_n < TOUCH_MAX_CHECKS) {
        g_check_name[g_check_n] = name;
        g_check_ok[g_check_n] = ok;
        g_check_n++;
    }
}

/* One drawn frame with the fingers `pts` on the glass. The hub's draw code registers its tap zones while it
 * draws: this registers `zone` (if any) the same way. */
static void touch_frame(const TouchPoint *pts, int n, const Rectangle *zone, int zone_key) {
    arcade_touch_test_fingers(pts, n);
    arcade_frame_begin();
    if (zone != NULL)
        arcade_touch_key_zone(*zone, zone_key);
    arcade_frame_end();
}

static TouchPoint finger(int id, float x, float y) {
    TouchPoint p = {id, x, y};
    return p;
}

/* A finger down on (x, y) for one frame, then lifted for one. */
static void tap(int id, float x, float y, const Rectangle *zone, int zone_key) {
    TouchPoint p = finger(id, x, y);
    touch_frame(&p, 1, zone, zone_key);
}

static void lift(const Rectangle *zone, int zone_key) {
    touch_frame(NULL, 0, zone, zone_key);
}

static int run_touch_check(int *ran) {
    g_check_n = 0;
    GameContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.player = "SMOKE";
    ctx.seed = 1;
    ctx.headless = true;
    arcade_touch_test_begin();

    const Rectangle view = arcade_view_bounds(); /* the window in design units */
    const float left = view.x, top = view.y, right = view.x + view.width, bottom = view.y + view.height;
    TouchLayout pad;
    touch_layout_fit(&pad, TOUCH_SCHEME_STICK, left, top, right, bottom);
    Osk kb;
    osk_init(&kb);
    osk_layout(&kb, (left + right) / 2.0f, bottom, arc_minf(1000.0f, right - left - 40.0f)); /* the hub's */

    /* -- the hub: a footer hint is a button -- */
    const Rectangle zone = {100.0f, 600.0f, 200.0f, 60.0f};
    arcade_flush_input();
    lift(&zone, KEY_L);
    expect("no finger, no key", !arcade_key_pressed(KEY_L));
    tap(3, 150.0f, 630.0f, &zone, KEY_L);
    expect("a tap on a zone presses its key", arcade_key_pressed(KEY_L));
    tap(3, 150.0f, 630.0f, &zone, KEY_L);
    expect("a finger that stays does not press again", !arcade_key_pressed(KEY_L));
    lift(&zone, KEY_L);
    tap(3, 150.0f, 630.0f, &zone, KEY_L);
    expect("the next tap presses again", arcade_key_pressed(KEY_L));
    lift(&zone, KEY_L);
    tap(4, 900.0f, 300.0f, &zone, KEY_L);
    expect("a tap outside the zone presses nothing", !arcade_key_pressed(KEY_L));
    tap(4, 150.0f, 630.0f, &zone, KEY_L);
    expect("a finger that slides into a zone does not press it", !arcade_key_pressed(KEY_L));
    lift(&zone, KEY_L);

    /* a finger that is already down when the screen changes belongs to the old screen */
    TouchPoint old = finger(7, 150.0f, 630.0f);
    arcade_touch_test_fingers(&old, 1);
    arcade_flush_input();
    touch_frame(&old, 1, &zone, KEY_L);
    expect("a finger down at a screen change is ignored", !arcade_key_pressed(KEY_L));
    lift(&zone, KEY_L);
    tap(7, 150.0f, 630.0f, &zone, KEY_L);
    expect("... until it is lifted and lands again", arcade_key_pressed(KEY_L));
    lift(&zone, KEY_L);

    /* -- the hub: the on-screen keyboard -- */
    arcade_flush_input();
    arcade_osk_open(true);
    lift(NULL, 0);
    int q = -1, shift = -1, enter = -1, del = -1;
    for (int i = 0; i < kb.count; i++) {
        if (kb.keys[i].kind == OSK_CHAR && kb.keys[i].ch == 'q')
            q = i;
        if (kb.keys[i].kind == OSK_SHIFT)
            shift = i;
        if (kb.keys[i].kind == OSK_ENTER)
            enter = i;
        if (kb.keys[i].kind == OSK_BACKSPACE)
            del = i;
    }
    if (q < 0 || shift < 0 || enter < 0 || del < 0) {
        expect("the keyboard has q, shift, Enter and Del", false);
    } else {
#define KEY_CENTRE(i) kb.keys[i].x + kb.keys[i].w / 2.0f, kb.keys[i].y + kb.keys[i].h / 2.0f
        tap(1, KEY_CENTRE(q), NULL, 0);
        expect("a key of the keyboard types its letter", arcade_text_char() == 'q');
        expect("... and only once", arcade_text_char() == 0);
        tap(1, KEY_CENTRE(q), NULL, 0);
        expect("a finger that stays on a key types it once", arcade_text_char() == 0);
        lift(NULL, 0);
        tap(1, KEY_CENTRE(shift), NULL, 0);
        lift(NULL, 0);
        tap(1, KEY_CENTRE(q), NULL, 0);
        expect("shift makes a capital", arcade_text_char() == 'Q');
        lift(NULL, 0);
        tap(1, KEY_CENTRE(del), NULL, 0);
        expect("Del is the Backspace key", arcade_key_pressed(KEY_BACKSPACE));
        lift(NULL, 0);
        tap(1, KEY_CENTRE(enter), NULL, 0);
        expect("Enter is the Enter key", arcade_key_pressed(KEY_ENTER));
        lift(NULL, 0);
    }
    expect("the keyboard is open until the screen changes", arcade_osk_is_open());
    arcade_flush_input();
    expect("the next screen starts without it", !arcade_osk_is_open());

    /* -- a game: stick, action button, pointer -- */
    arcade_loop_begin(&ctx);
    ArcadeInput in;
    lift(NULL, 0);
    tap(0, pad.stick.x + pad.stick.r, pad.stick.y, NULL, 0);
    arcade_poll(&in);
    expect("the stick moves the player", in.move_x > 0.9f && in.move_y == 0.0f && !in.fire);
    TouchPoint two[3] = {finger(0, pad.stick.x + pad.stick.r, pad.stick.y),
                         finger(1, pad.action.x, pad.action.y), finger(2, 640.0f, 360.0f)};
    touch_frame(two, 3, NULL, 0);
    arcade_poll(&in);
    expect("the action button is Space", in.action && in.action_pressed);
    expect("another finger is the pointer",
           in.fire && in.fire_pressed && in.aim_x == 640.0f && in.aim_y == 360.0f);
    expect("all three work at once", in.move_x > 0.9f);
    lift(NULL, 0);
    arcade_poll(&in);
    expect("lifting every finger releases everything", in.move_x == 0.0f && !in.action && !in.fire);

    /* -- a game: back asks twice -- */
    tap(5, pad.back.x, pad.back.y, NULL, 0);
    expect("the first tap on back only asks", !arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);
    tap(5, pad.back.x, pad.back.y, NULL, 0);
    expect("the second one leaves the game", arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);
    tap(5, pad.back.x, pad.back.y, NULL, 0);
    lift(NULL, 0);
    for (int i = 0; i < 2 * ARC_FPS + 5; i++)
        lift(NULL, 0);
    tap(5, pad.back.x, pad.back.y, NULL, 0);
    expect("... but not when the question has timed out", !arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);

    /* -- a game: the keyboard button, and typing in a game -- */
    tap(6, pad.keys.x, pad.keys.y, NULL, 0);
    expect("the keyboard button opens the keyboard", arcade_osk_is_open());
    lift(NULL, 0);
    osk_layout(&kb, (left + right) / 2.0f, bottom,
               arc_minf(840.0f, right - left - 40.0f)); /* in a game: narrower */
    if (q >= 0) {
        tap(6, KEY_CENTRE(q), NULL, 0);
        arcade_poll(&in);
        expect("a key typed in a game arrives as ArcadeInput.typed", in.typed == 'q');
        expect("... and is not a shot", !in.fire_pressed && !in.fire);
        lift(NULL, 0);
    }
    tap(6, pad.keys.x, pad.keys.y, NULL, 0);
    expect("the button closes it again", !arcade_osk_is_open());
    lift(NULL, 0);

    /* a finger down on the menu when the game starts is not a shot */
    TouchPoint menu = finger(9, 640.0f, 360.0f);
    arcade_touch_test_fingers(&menu, 1);
    arcade_flush_input();
    arcade_loop_begin(&ctx);
    touch_frame(&menu, 1, NULL, 0);
    arcade_poll(&in);
    expect("the finger that started the game is not a shot", !in.fire && !in.fire_pressed);
#undef KEY_CENTRE

    /* -- a lane game (Beat Dodge, Beat Catch): a left button, a right button, and taps on the lanes -- */
    lift(NULL, 0);
    arcade_flush_input();
    arcade_loop_begin(&ctx);
    arcade_touch_scheme(TOUCH_SCHEME_LEFT_RIGHT);
    TouchLayout lanes;
    touch_layout_fit(&lanes, TOUCH_SCHEME_LEFT_RIGHT, left, top, right, bottom);
    expect("the two buttons sit on opposite sides", lanes.stick.x < 640.0f && lanes.action.x > 640.0f);
    lift(NULL, 0);
    tap(0, lanes.stick.x, lanes.stick.y, NULL, 0);
    arcade_poll(&in);
    expect("the left button steps left", in.left_pressed && !in.right_pressed && in.move_x < 0.0f);
    expect("... and is not Space", !in.action && !in.action_pressed);
    tap(0, lanes.stick.x, lanes.stick.y, NULL, 0);
    arcade_poll(&in);
    expect("held, it stays left but steps once", !in.left_pressed && in.move_x < 0.0f);
    lift(NULL, 0);
    tap(1, lanes.action.x, lanes.action.y, NULL, 0);
    arcade_poll(&in);
    expect("the right button steps right", in.right_pressed && !in.left_pressed && in.move_x > 0.0f);
    lift(NULL, 0);
    tap(2, 640.0f, 360.0f, NULL, 0);
    arcade_poll(&in);
    expect("a tap on the playfield is the pointer (a lane tap)",
           in.fire_pressed && in.aim_x == 640.0f && in.aim_y == 360.0f && in.move_x == 0.0f);
    TouchPoint slide = finger(2, 800.0f, 360.0f);
    touch_frame(&slide, 1, NULL, 0);
    arcade_poll(&in);
    expect("a finger that slides on keeps the pointer", in.fire && !in.fire_pressed && in.aim_x == 800.0f);
    lift(NULL, 0);

    /* a thumb that is already on the glass when the game swaps the stick for the buttons (the finger that
     * tapped "Play" on the select screen, say) must not press one: it counts again after it is lifted */
    lift(NULL, 0);
    arcade_loop_begin(&ctx); /* the select screen: the stick */
    TouchPoint rest = finger(3, lanes.stick.x + 0.6f * lanes.stick.r, lanes.stick.y); /* off the centre */
    touch_frame(&rest, 1, NULL, 0);
    arcade_poll(&in);
    expect("(the thumb rests on the stick of the screen before)", in.move_x != 0.0f);
    arcade_touch_scheme(TOUCH_SCHEME_LEFT_RIGHT); /* the run starts, with the thumb still down */
    touch_frame(&rest, 1, NULL, 0);
    arcade_poll(&in);
    expect("a finger down when the buttons appear is not a step",
           !in.left_pressed && !in.right_pressed && in.move_x == 0.0f);
    lift(NULL, 0);
    tap(3, lanes.stick.x, lanes.stick.y, NULL, 0);
    arcade_poll(&in);
    expect("... until it is lifted and lands again", in.left_pressed);
    lift(NULL, 0);

    /* a menu inside a game (Beat Dodge's song list): taps only, and "back" in the corner */
    lift(NULL, 0);
    for (int i = 0; i < 2 * ARC_FPS + 5; i++) /* a question about leaving, if one is open, has timed out */
        lift(NULL, 0);
    arcade_loop_begin(&ctx);
    arcade_touch_scheme(TOUCH_SCHEME_POINTER);
    TouchLayout menu_pad;
    touch_layout_fit(&menu_pad, TOUCH_SCHEME_POINTER, left, top, right, bottom);
    lift(NULL, 0);
    tap(0, pad.stick.x, pad.stick.y, NULL, 0); /* where the stick is in a game: here it is a song of a list */
    arcade_poll(&in);
    expect("in a menu a tap where the stick would be is a tap",
           in.fire_pressed && in.aim_x == pad.stick.x && in.move_x == 0.0f && !in.left_pressed);
    lift(NULL, 0);
    tap(1, pad.action.x, pad.action.y, NULL, 0); /* ... and where the action button would be: PLAY */
    arcade_poll(&in);
    expect("... and so is one where the action button would be", in.fire_pressed && !in.action_pressed);
    lift(NULL, 0);
    /* Beat Dodge's slide control uses this same scheme in a run: the whole screen is the slider, so a finger
     * that lands where an arrow button would be is the pointer, and as it slides the pointer follows it */
    tap(2, pad.stick.x, pad.stick.y, NULL, 0);
    TouchPoint sliding = finger(2, pad.action.x, pad.stick.y);
    touch_frame(&sliding, 1, NULL, 0);
    arcade_poll(&in);
    expect("a finger sliding across the screen drags the pointer (slide control)",
           in.fire && !in.left_pressed && !in.right_pressed && in.move_x == 0.0f && in.aim_x == pad.action.x);
    lift(NULL, 0);
    arcade_poll(&in);
    expect("... and when it lifts the pointer stays where it was (the lane does not snap back)",
           !in.fire && in.aim_x == pad.action.x);
    tap(2, pad.keys.x, pad.keys.y, NULL, 0);
    expect("a menu has no keyboard button", !arcade_osk_is_open());
    lift(NULL, 0);
    tap(3, menu_pad.back.x, menu_pad.back.y, NULL, 0);
    arcade_poll(&in);
    expect("back is in the corner and asks first", !arcade_key_pressed(KEY_ESCAPE) && !in.fire_pressed);
    lift(NULL, 0);
    tap(3, menu_pad.back.x, menu_pad.back.y, NULL, 0);
    expect("... and leaves on the second tap", arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);

    /* soft keys: a game's hotkeys (R, P) as buttons on the right edge, with no keyboard on the screen */
    lift(NULL, 0);
    for (int i = 0; i < 2 * ARC_FPS + 5; i++)
        lift(NULL, 0);
    arcade_loop_begin(&ctx);
    arcade_touch_scheme(TOUCH_SCHEME_POINTER);
    arcade_touch_keys("RP");
    TouchLayout soft;
    touch_layout_fit(&soft, TOUCH_SCHEME_POINTER, left, top, right, bottom);
    lift(NULL, 0);
    tap(0, soft.key[0].x, soft.key[0].y, NULL, 0);
    arcade_poll(&in);
    expect("a soft key types its letter", in.typed == 'R');
    expect("... and is not a tap on the field", !in.fire && !in.fire_pressed);
    tap(0, soft.key[0].x, soft.key[0].y, NULL, 0);
    arcade_poll(&in);
    expect("a finger that stays types it once", in.typed == 0);
    lift(NULL, 0);
    tap(1, soft.key[1].x, soft.key[1].y, NULL, 0);
    arcade_poll(&in);
    expect("the second soft key types the second letter", in.typed == 'P');
    expect("... without opening the keyboard", !arcade_osk_is_open());
    lift(NULL, 0);
    tap(2, 640.0f, 360.0f, NULL, 0);
    arcade_poll(&in);
    expect("the rest of the field is still the pointer", in.fire_pressed && in.typed == 0);
    lift(NULL, 0);
    arcade_loop_begin(&ctx); /* the next game: the stick, and no soft keys unless it asks */
    tap(0, pad.key[0].x, pad.key[0].y, NULL, 0);
    arcade_poll(&in);
    expect("a new loop has no soft keys", in.typed == 0 && in.fire_pressed);
    lift(NULL, 0);
    /* a thumb already down where a soft key appears does not press it (it counts after it is lifted) */
    arcade_loop_begin(&ctx);
    TouchPoint thumb = finger(4, pad.key[0].x, pad.key[0].y);
    touch_frame(&thumb, 1, NULL, 0);
    arcade_touch_keys("R");
    touch_frame(&thumb, 1, NULL, 0);
    arcade_poll(&in);
    expect("a finger down when the soft keys appear is not a press", in.typed == 0 && !in.fire);
    lift(NULL, 0);
    tap(4, pad.key[0].x, pad.key[0].y, NULL, 0);
    arcade_poll(&in);
    expect("... until it is lifted and lands again", in.typed == 'R');
    lift(NULL, 0);

    /* -- a game flown with the fingers (Synthwave City): two pointers, soft keys, and the hub lending its
     * screen -- */
    lift(NULL, 0);
    arcade_loop_begin(&ctx);
    arcade_touch_scheme(TOUCH_SCHEME_FINGERS);
    arcade_touch_keys("GT");
    TouchLayout fl;
    touch_layout_fit(&fl, TOUCH_SCHEME_FINGERS, left, top, right, bottom);
    TouchPoint pair[3] = {finger(1, 400.0f, 300.0f), finger(2, 800.0f, 350.0f), finger(3, 600.0f, 500.0f)};
    touch_frame(pair, 2, NULL, 0);
    arcade_poll(&in);
    expect("fingers: two fingers are two pointers", in.touches == 2 && in.fire);
    expect("... the first is the aim, the second the other one", fabsf(in.aim_x - 400.0f) < 1.0f &&
                                                                     fabsf(in.aim2_x - 800.0f) < 1.0f &&
                                                                     fabsf(in.aim2_y - 350.0f) < 1.0f);
    touch_frame(pair, 3, NULL, 0);
    arcade_poll(&in);
    expect("... and a third one counts for nothing", in.touches == 2);
    lift(NULL, 0);
    tap(4, fl.key[0].x, fl.key[0].y, NULL, 0);
    arcade_poll(&in);
    expect("fingers: a soft key still types its letter", in.typed == 'G' && in.touches == 0 && !in.fire);
    lift(NULL, 0);
    tap(5, fl.back.x, fl.back.y, NULL, 0);
    expect("fingers: inside a game, back asks first (it can end the run)", !arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);
    arcade_poll(&in);

    /* the hub lends its screen: no question, and the finger that tapped to start is not a pointer */
    arcade_flush_input();
    const Rectangle fzone = {100.0f, 600.0f, 200.0f, 60.0f};
    lift(&fzone, KEY_L);
    expect("hub: a tap inside a zone is a zone's", arcade_touch_zone_at(150.0f, 630.0f));
    expect("... a tap elsewhere is not", !arcade_touch_zone_at(640.0f, 300.0f));
    TouchPoint starter = finger(8, 640.0f, 360.0f);
    arcade_touch_test_fingers(&starter, 1); /* the tap that makes the hub fly the city is still down... */
    arcade_touch_controls(true);
    touch_frame(&starter, 1, NULL, 0); /* (no scheme or soft keys asked for yet: they would skip it too) */
    arcade_poll(&in);
    expect("hub: the tap that started the flight is no pointer", in.touches == 0 && !in.fire);
    arcade_touch_scheme(TOUCH_SCHEME_FINGERS);
    arcade_touch_keys("GVTB");
    lift(NULL, 0);
    tap(8, 640.0f, 360.0f, NULL, 0);
    arcade_poll(&in);
    expect("... until it is lifted and lands again", in.touches == 1 && in.fire);
    lift(NULL, 0);
    tap(9, fl.back.x, fl.back.y, NULL, 0);
    expect("hub: back is one tap: the menu again", arcade_key_pressed(KEY_ESCAPE));
    lift(NULL, 0);
    arcade_touch_controls(false);
    tap(9, fl.back.x, fl.back.y, NULL, 0);
    arcade_poll(&in);
    expect("hub: given back, there is no back button", !arcade_key_pressed(KEY_ESCAPE) && in.touches == 0);
    lift(NULL, 0);

    /* the next loop (the menu, the next game) starts with the stick again */
    arcade_loop_begin(&ctx);
    tap(0, pad.stick.x + pad.stick.r, pad.stick.y, NULL, 0);
    arcade_poll(&in);
    expect("a new loop goes back to the stick", in.move_x > 0.9f);

    lift(NULL, 0);
    arcade_flush_input();
    arcade_touch_test_end();

    int failed = 0;
    for (int i = 0; i < g_check_n; i++)
        failed += g_check_ok[i] ? 0 : 1;
    printf("SMOKE %-14s %d scripted-finger checks, %d failed -> %s\n", "hub_touch", g_check_n, failed,
           failed == 0 ? "OK" : "FAIL");
    for (int i = 0; i < g_check_n; i++)
        if (!g_check_ok[i])
            printf("  FAILED: %s\n", g_check_name[i]);
    (*ran)++;
    return failed == 0 ? 0 : 1;
}

/* ---- tilt ---------------------------------------------------------------------------------------------
 * The maths of the tilt is unit-tested (tests/test_accel.c) and Post It's use of it too. This checks the
 * layer between them and the games (arcade_tilt_*), with the made-up phone that rocks (ARCADE_ACCEL_SIM)
 * standing in for the sensor, and then plays Post It steered by it. */

static int run_tilt_check(const GameDef *post_it, const GameContext *base, const char *out_dir, int *ran) {
    g_check_n = 0;
    GameContext ctx = *base;
    ctx.max_frames = 0;
    float x = 0.0f, y = 0.0f;

    arcade_tilt_test_sim(false);
    expect("no sensor, no tilt", !arcade_tilt_use(true) && !arcade_tilt(&x, &y));

    arcade_tilt_test_sim(true);
    arcade_loop_begin(&ctx);
    expect("a loop starts without the tilt", !arcade_tilt(&x, &y));
    expect("the made-up phone is there to ask for", arcade_tilt_use(true));
    expect("nothing is read before the first frame", !arcade_tilt(&x, &y));
    arcade_frame_begin();
    arcade_frame_end();
    expect("the first reading arrives with the first frame", arcade_tilt(&x, &y));
    expect("level while the hand settles", x == 0.0f && y == 0.0f);
    float max_x = 0.0f, min_x = 0.0f, max_y = 0.0f, min_y = 0.0f;
    float early_x = 0.0f, early_y = 0.0f;
    bool in_range = true;
    for (int i = 0; i < 60 * 14; i++) { /* a bit more than one swing of the slower rocking */
        arcade_frame_begin();
        arcade_frame_end();
        if (!arcade_tilt(&x, &y)) {
            in_range = false;
            break;
        }
        in_range = in_range && x >= -1.0f && x <= 1.0f && y >= -1.0f && y <= 1.0f;
        if (i == 88) { /* 1.5 s in: a second after the pose was locked, the phone rolled to its right and its
                          top edge rose */
            early_x = x;
            early_y = y;
        }
        max_x = x > max_x ? x : max_x;
        min_x = x < min_x ? x : min_x;
        max_y = y > max_y ? y : max_y;
        min_y = y < min_y ? y : min_y;
    }
    expect("the tilt stays within -1..1", in_range);
    expect("the right and the left edge both get to be the low one", max_x > 0.3f && min_x < -0.3f);
    expect("so do the top and the bottom edge", max_y > 0.2f && min_y < -0.2f);
    expect("the right edge low is x > 0, the top edge high is y < 0", early_x > 0.3f && early_y < -0.2f);
    arcade_tilt_recentre();
    arcade_frame_begin();
    arcade_frame_end();
    expect("recentring makes it level again", arcade_tilt(&x, &y) && x == 0.0f && y == 0.0f);
    arcade_loop_begin(&ctx);
    expect("the next loop starts without the tilt", !arcade_tilt(&x, &y));
    expect("... and can ask for it again, with nothing read yet",
           arcade_tilt_use(true) && !arcade_tilt(&x, &y));
    expect("letting it go", !arcade_tilt_use(false) && !arcade_tilt(&x, &y));

    /* Post It, steered by the made-up phone (the touch test mode makes arcade_poll read the real input, not
     * the monkey: there is no finger, so nothing but the tilt moves the world) */
    int failed = 0;
    if (post_it != NULL) {
        char shot[600];
        snprintf(shot, sizeof(shot), "%s/post_it_tilt.png", out_dir);
        ctx.max_frames = 600;
        ctx.screenshot_path = shot;
        arcade_touch_test_begin();
        arcade_touch_test_fingers(NULL, 0);
        GameResult r = post_it->play(&ctx);
        arcade_touch_test_end();
        expect("Post It plays on the tilt and draws", r.score >= 1 && arcade_screenshot_ok());
        expect("the tilt is let go when the game ends", !arcade_tilt(&x, &y));
    }
    arcade_tilt_test_sim(false);
    arcade_flush_input();

    for (int i = 0; i < g_check_n; i++)
        failed += g_check_ok[i] ? 0 : 1;
    printf("SMOKE %-14s %d tilt checks, %d failed -> %s\n", "tilt", g_check_n, failed,
           failed == 0 ? "OK" : "FAIL");
    for (int i = 0; i < g_check_n; i++)
        if (!g_check_ok[i])
            printf("  FAILED: %s\n", g_check_name[i]);
    (*ran)++;
    return failed == 0 ? 0 : 1;
}

/* A game that draws a touch layout of its own (the sandbox's bar of buttons and picker) is played once more
 * with the touch screen on and no finger on it: the layout must draw and the frame must not be flat. The
 * layout's rules are unit-tested; this is the front-end that draws them. Returns 1 if it failed. */
static int run_touch_layout_game(const GameDef *g, const GameContext *base, char *shot, size_t shot_size,
                                 const char *out_dir, int *ran) {
    GameContext ctx = *base;
    ctx.max_frames = 90;
    snprintf(shot, shot_size, "%s/%s_touch.png", out_dir, g->id);
    ctx.screenshot_path = shot;
    arcade_touch_test_begin();
    GameResult r = g->play(&ctx);
    arcade_touch_test_end();
    bool ok = r.score >= 0 && arcade_screenshot_ok();
    printf("SMOKE %-14s touch layout frames<=%d screenshot=%s -> %s\n", g->id, ctx.max_frames, shot,
           ok ? "OK" : "FAIL");
    (*ran)++;
    return ok ? 0 : 1;
}

int smoke_run(const CliOptions *opt, const char *data_dir, const char *assets_dir) {
    arcade_gfx_init_sized(true, assets_dir, opt->width, opt->height, false); /* --size: the frame size */
    if (!IsWindowReady()) {
        fprintf(stderr, "smoke: could not open a window / software framebuffer\n");
        return 1;
    }
    MakeDirectory(opt->out_dir);

    AppState *app = NULL;
    static AppState storage; /* AppState holds a ~190 KB leaderboard: static, not stack */
    app = &storage;
    app_sort_games(app);

    /* every game is smoke-tested, the ones parked in deferred/ included: deferring hides a game, not its bugs
     */
    const GameDef *all[128];
    int all_count = app_all_games(app, all, (int)ARC_ARRAY_LEN(all));

    int ran = 0, failed = 0;
    for (int i = 0; i < all_count; i++) {
        const GameDef *g = all[i];
        if (strcmp(opt->smoke_target, "all") != 0 && strcmp(opt->smoke_target, g->id) != 0)
            continue;

        char shot[600];
        snprintf(shot, sizeof(shot), "%s/%s.png", opt->out_dir, g->id);
        GameContext ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.player = "SMOKE";
        ctx.seed = opt->seed;
        ctx.headless = true;
        ctx.max_frames = opt->frames;
        ctx.data_dir = data_dir;
        ctx.assets_dir = assets_dir;
        ctx.screenshot_path = shot;

        GameResult r = g->play(&ctx);
        bool ok = r.score >= 0 && arcade_screenshot_ok();
        printf("SMOKE %-14s frames<=%d score=%d finished=%d screenshot=%s -> %s\n", g->id, opt->frames,
               r.score, r.finished ? 1 : 0, shot, ok ? "OK" : "FAIL");
        if (!ok)
            failed++;
        ran++;
        /* the games whose touch screen is drawn differently from the stick and the button */
        if (strcmp(g->id, "sandbox") == 0 || strcmp(g->id, "synthwave_city") == 0)
            failed += run_touch_layout_game(g, &ctx, shot, sizeof(shot), opt->out_dir, &ran);
    }
    if (strcmp(opt->smoke_target, "all") == 0 || strcmp(opt->smoke_target, "hub") == 0)
        failed += run_hub_previews(opt, app, data_dir, assets_dir, &ran) + run_tub_check(opt, &ran) +
                  run_city_check(opt, app, data_dir, assets_dir, &ran) + run_touch_check(&ran);
    if (strcmp(opt->smoke_target, "all") == 0 || strcmp(opt->smoke_target, "hub") == 0 ||
        strcmp(opt->smoke_target, "post_it") == 0) {
        const GameDef *post_it = NULL;
        for (int i = 0; i < all_count; i++)
            if (strcmp(all[i]->id, "post_it") == 0)
                post_it = all[i];
        GameContext base;
        memset(&base, 0, sizeof(base));
        base.player = "SMOKE";
        base.seed = opt->seed;
        base.headless = true;
        base.data_dir = data_dir;
        base.assets_dir = assets_dir;
        failed += run_tilt_check(post_it, &base, opt->out_dir, &ran);
    }
    arcade_gfx_shutdown();
    if (ran == 0) {
        fprintf(stderr, "smoke: no registered game matches '%s' (try --list)\n", opt->smoke_target);
        return 1;
    }
    printf("smoke: %d game(s) run, %d failed\n", ran, failed);
    return failed ? 1 : 0;
}
