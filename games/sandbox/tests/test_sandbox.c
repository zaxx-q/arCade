#include "arcade_test.h"
#include "sandbox_logic.h"

static sbx_State g_s; /* big: keep off the stack */

static ArcadeInput idle(void) {
    ArcadeInput in;
    arcade_input_clear(&in);
    return in;
}

static void test_init_and_idle_stepping(void) {
    sbx_init(&g_s, 1);
    CHECK(!sbx_is_over(&g_s));
    sandbox_clear(&g_s.world); /* the starter scene has seeds that grow: use a lifeless one here */
    for (int x = 20; x < 60; x++)
        sandbox_set(&g_s.world, x, 100, EL_STONE);
    int before = sbx_score(&g_s);
    ArcadeInput in = idle();
    for (int i = 0; i < 10; i++)
        sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.ticks, 10);
    CHECK_EQ_INT(sbx_score(&g_s), before); /* nothing painted, nothing created */
}

static void test_select_element_and_paint(void) {
    sbx_init(&g_s, 1);
    ArcadeInput in = idle();
    in.typed = '2';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_WATER);
    in = idle();
    in.fire = true;
    in.aim_x = 100.0f * SBX_CELL;
    in.aim_y = 20.0f * SBX_CELL;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_WATER) > 0);
}

static void test_clear_pause_and_brush(void) {
    sbx_init(&g_s, 1);
    ArcadeInput in = idle();
    in.action_pressed = true;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(g_s.paused);
    unsigned t = g_s.ticks;
    in = idle();
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.ticks, t); /* paused: the world does not advance */
    in = idle();
    in.typed = '+';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.brush, 4);
    in = idle();
    in.typed = 'c';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
}

static void test_monkey_is_safe(void) {
    sbx_init(&g_s, 2);
    ArcadeMonkey m;
    arcade_monkey_init(&m, 8);
    for (int i = 0; i < 3000; i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        sbx_step(&g_s, &in, ARC_DT);
        CHECK(g_s.brush >= 0 && g_s.brush <= 12);
        CHECK(sandbox_palette_index(g_s.element) >= 0); /* the selection is always a visible element */
    }
    CHECK(sbx_score(&g_s) >= 0);
}

/* Centre of palette slot `i` in window pixels. */
static float slot_x(int i) {
    return (float)(SBX_PAL_X + (i % SBX_PAL_COLS) * SBX_PAL_SLOT_W + SBX_PAL_SLOT_W / 2);
}
static float slot_y(int i) {
    return (float)(SBX_PAL_Y + (i / SBX_PAL_COLS) * SBX_PAL_SLOT_H + SBX_PAL_SLOT_H / 2);
}

static void test_palette_geometry(void) {
    int n = sandbox_palette_count();
    CHECK(n <= SBX_PAL_COLS * SBX_PAL_ROWS); /* every element has a slot */
    CHECK(SBX_PAL_X >= 0 && SBX_PAL_X + SBX_PAL_COLS * SBX_PAL_SLOT_W <= ARC_SCREEN_W);
    CHECK(SBX_PAL_Y + SBX_PAL_ROWS * SBX_PAL_SLOT_H <= ARC_SCREEN_H);
    for (int i = 0; i < n; i++)
        CHECK_EQ_INT(sbx_palette_slot_at(slot_x(i), slot_y(i)), i); /* the slot centre hits its own slot */
    CHECK_EQ_INT(sbx_palette_slot_at(slot_x(n), slot_y(n)), -1);    /* the spare slot at the end is empty */
    CHECK_EQ_INT(sbx_palette_slot_at(5.0f, 5.0f), -1);              /* the world is not the palette */
    CHECK(sbx_over_panel(slot_x(0), slot_y(0)));
    CHECK(!sbx_over_panel(640.0f, 300.0f));
    /* the world ends exactly where the panel begins: no cell hides behind the panel */
    CHECK(SBX_H * SBX_CELL <= SBX_PAL_Y - SBX_PAL_PAD);
    CHECK(!sbx_over_panel(640.0f, (float)(SBX_H * SBX_CELL) - 1.0f));
    CHECK(sbx_over_panel(640.0f, (float)(SBX_H * SBX_CELL)));
}

static void test_click_on_palette_selects_without_painting(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    int lava = sandbox_palette_index(EL_LAVA);
    ArcadeInput in = idle();
    in.aim_x = slot_x(lava);
    in.aim_y = slot_y(lava);
    in.fire = in.fire_pressed = true;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_LAVA);
    CHECK_EQ_INT(sbx_score(&g_s), 0); /* the click went to the palette, not to the world below it */
    /* dragging the pressed mouse up onto the world must not paint either */
    in = idle();
    in.fire = true;
    in.aim_x = 600.0f;
    in.aim_y = 200.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sandbox_count(&g_s.world, EL_LAVA), 0);
    /* once the button is released and pressed again over the world, painting works */
    in = idle();
    sbx_step(&g_s, &in, ARC_DT);
    in.fire = in.fire_pressed = true;
    in.aim_x = 600.0f;
    in.aim_y = 200.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_LAVA) > 0);
}

static void test_a_run_counts_only_once_the_player_painted(void) {
    sbx_init(&g_s, 1);
    CHECK(!sbx_painted(&g_s)); /* the starter scene already has a score, but it is not the player's */
    ArcadeInput in = idle();
    for (int i = 0; i < 30; i++)
        sbx_step(&g_s, &in, ARC_DT);
    CHECK(!sbx_painted(&g_s)); /* time passing (seeds sprouting) is not painting */
    in.typed = 'c';            /* neither are the keys that clear or reset the world */
    sbx_step(&g_s, &in, ARC_DT);
    in.typed = 'r';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(!sbx_painted(&g_s));
    /* a click on the palette picks an element: still not painting */
    int lava = sandbox_palette_index(EL_LAVA);
    in = idle();
    in.aim_x = slot_x(lava);
    in.aim_y = slot_y(lava);
    in.fire = in.fire_pressed = true;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(!sbx_painted(&g_s));
    /* the same press dragged up onto the world must not paint either (see test_click_on_palette...) */
    in = idle();
    in.fire = true;
    in.aim_x = 600.0f;
    in.aim_y = 200.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(!sbx_painted(&g_s));
    /* a fresh press over the world paints, and the flag stays set afterwards */
    in = idle();
    sbx_step(&g_s, &in, ARC_DT);
    in.fire = in.fire_pressed = true;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sbx_painted(&g_s));
    in = idle();
    in.typed = 'c';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sbx_painted(&g_s));
    /* the right button counts too: erasing is playing */
    sbx_init(&g_s, 1);
    CHECK(!sbx_painted(&g_s));
    in = idle();
    in.alt = in.alt_pressed = true;
    in.aim_x = 100.0f;
    in.aim_y = 100.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sbx_painted(&g_s));
}

static void test_cannot_paint_through_the_panel(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    ArcadeInput in = idle();
    in.fire = true;
    in.alt = true;
    int empty = sandbox_palette_count(); /* the first slot that holds no element */
    in.aim_x = slot_x(empty);
    in.aim_y = slot_y(empty);
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
    CHECK_EQ_INT(g_s.element, EL_SAND); /* clicking an empty slot does not change the selection */
}

static void test_right_mouse_erases_by_default(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    CHECK_EQ_INT(g_s.element2, EL_EMPTY); /* the second slot starts as the eraser */
    sandbox_paint(&g_s.world, 100, 30, 6, EL_STONE);
    int before = sbx_score(&g_s);
    ArcadeInput in = idle();
    in.alt = true;
    in.aim_x = 100.0f * SBX_CELL;
    in.aim_y = 30.0f * SBX_CELL;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sbx_score(&g_s) < before);
}

static void test_right_click_on_a_slot_sets_the_second_element(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    int water = sandbox_palette_index(EL_WATER);
    ArcadeInput in = idle();
    in.aim_x = slot_x(water);
    in.aim_y = slot_y(water);
    in.alt = in.alt_pressed = true;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element2, EL_WATER);
    CHECK_EQ_INT(g_s.element, EL_SAND); /* the left button's element is untouched */
    CHECK_EQ_INT(sbx_score(&g_s), 0);   /* and the click painted nothing */
    /* dragging the pressed right button up onto the world must not paint either */
    in = idle();
    in.alt = true;
    in.aim_x = 600.0f;
    in.aim_y = 200.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sandbox_count(&g_s.world, EL_WATER), 0);
    /* a fresh right press over the world now paints the second element ... */
    in = idle();
    sbx_step(&g_s, &in, ARC_DT);
    in.alt = in.alt_pressed = true;
    in.aim_x = 600.0f;
    in.aim_y = 200.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_WATER) > 0);
    CHECK_EQ_INT(sandbox_count(&g_s.world, EL_SAND), 0); /* ... and the left element stays out of it */
}

static void test_left_and_right_buttons_paint_their_own_element(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    sbx_select(&g_s, sandbox_palette_index(EL_STONE));
    sbx_select2(&g_s, sandbox_palette_index(EL_LAVA));
    ArcadeInput in = idle();
    in.fire = true;
    in.aim_x = 60.0f * SBX_CELL;
    in.aim_y = 30.0f * SBX_CELL;
    sbx_step(&g_s, &in, ARC_DT);
    in = idle();
    in.alt = true;
    in.aim_x = 200.0f * SBX_CELL;
    in.aim_y = 30.0f * SBX_CELL;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_STONE) > 0);
    CHECK(sandbox_count(&g_s.world, EL_LAVA) > 0);
    sbx_select2(&g_s, 9999); /* out of range: ignored */
    CHECK_EQ_INT(g_s.element2, EL_LAVA);
}

static void test_x_swaps_the_two_elements(void) {
    sbx_init(&g_s, 1);
    sbx_select2(&g_s, sandbox_palette_index(EL_FIRE));
    ArcadeInput in = idle();
    in.typed = 'x';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_FIRE);
    CHECK_EQ_INT(g_s.element2, EL_SAND);
    in.typed = 'X';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_SAND);
    CHECK_EQ_INT(g_s.element2, EL_FIRE);
}

static void test_number_keys_pick_the_first_row(void) {
    sbx_init(&g_s, 1);
    for (int k = 0; k <= 9; k++) {
        ArcadeInput in = idle();
        in.typed = '0' + k;
        sbx_step(&g_s, &in, ARC_DT);
        CHECK_EQ_INT(g_s.element, sandbox_palette_id(k));
    }
    ArcadeInput in = idle();
    in.typed = '3';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_STONE); /* 0-3 still mean eraser, sand, water, stone */
}

static void test_bracket_keys_and_wheel_cycle_and_wrap(void) {
    sbx_init(&g_s, 1);
    int n = sandbox_palette_count();
    ArcadeInput in = idle();
    in.typed = '[';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_EMPTY); /* sand is slot 1: one step back is the eraser */
    in.typed = '[';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, sandbox_palette_id(n - 1)); /* and one more wraps to the last element */
    in = idle();
    in.typed = ']';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, EL_EMPTY);
    in = idle();
    in.wheel = 3;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, sandbox_palette_id(3));
    in.wheel = -7;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element, sandbox_palette_id(n - 4)); /* the wheel wraps in both directions */
    for (int i = 0; i < 3 * n; i++) {                     /* a full tour never lands on a hidden element */
        in = idle();
        in.wheel = 1;
        sbx_step(&g_s, &in, ARC_DT);
        CHECK(!(sandbox_element(g_s.element)->flags & EF_HIDDEN));
    }
}

static void test_starter_scene_and_reset(void) {
    sbx_init(&g_s, 1);
    CHECK(sandbox_count(&g_s.world, EL_WATER) > 100);
    CHECK_EQ_INT(sandbox_count(&g_s.world, EL_SEED), 3);
    CHECK(sandbox_count(&g_s.world, EL_SOIL) > 100);
    ArcadeInput in = idle();
    for (int i = 0; i < 400; i++)
        sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_PLANT) > 0); /* the seeds sprout by themselves on the soil */
    in.typed = 'c';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
    in.typed = 'r';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sandbox_count(&g_s.world, EL_SEED), 3); /* R brings the starter scene back */
}

/* Centre of world cell (cx, cy) in window pixels. */
static float cell_px(int c) {
    return (float)(c * SBX_CELL + SBX_CELL / 2);
}

static void test_hover_probe_reports_element_and_temperature(void) {
    sbx_init(&g_s, 1);
    sandbox_clear(&g_s.world);
    sandbox_set(&g_s.world, 50, 40, EL_STEEL);
    sandbox_set_temp(&g_s.world, 50, 40, 321);
    ElementId id = EL_SAND;
    int t = 0;
    CHECK(sbx_probe(&g_s, cell_px(50), cell_px(40), &id, &t));
    CHECK_EQ_INT(id, EL_STEEL);
    CHECK_EQ_INT(t, 321);
    CHECK(sbx_probe(&g_s, cell_px(60), cell_px(40), &id, &t)); /* empty space still has a temperature */
    CHECK_EQ_INT(id, EL_EMPTY);
    CHECK_EQ_INT(t, SANDBOX_AMBIENT);
    CHECK(!sbx_probe(&g_s, slot_x(0), slot_y(0), &id, &t)); /* on the palette: nothing to read */
    CHECK(!sbx_probe(&g_s, -5.0f, 10.0f, &id, &t));         /* outside the window */
    CHECK(!sbx_probe(&g_s, 5000.0f, 10.0f, &id, &t));
}

static void test_thermal_view_key_toggles(void) {
    sbx_init(&g_s, 1);
    CHECK(!g_s.world.heat_view);
    ArcadeInput in = idle();
    in.typed = 't';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(g_s.world.heat_view);
    in.typed = 'T';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(!g_s.world.heat_view);
    in.typed = 'T';
    sbx_step(&g_s, &in, ARC_DT);
    CHECK(g_s.world.heat_view);
    in.typed = 'C'; /* the thermal view is a view only: clearing the world leaves it on */
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
    CHECK(g_s.world.heat_view);
}

static void test_the_starter_kettle_heats_and_boils(void) {
    sbx_init(&g_s, 1);
    ElementId id;
    int t;
    ArcadeInput in = idle();
    in.aim_x = cell_px(164); /* the middle of the kettle's water */
    in.aim_y = cell_px(145);
    CHECK(sbx_probe(&g_s, in.aim_x, in.aim_y, &id, &t));
    CHECK_EQ_INT(id, EL_WATER);
    CHECK_EQ_INT(t, SANDBOX_AMBIENT);
    for (int i = 0; i < 120; i++)
        sbx_step(&g_s, &in, ARC_DT);
    CHECK(sbx_probe(&g_s, in.aim_x, in.aim_y, &id, &t));
    CHECK(t > 50);                                   /* the heater has warmed the water through the steel */
    CHECK(sandbox_temp(&g_s.world, 170, 148) > 300); /* the steel plate is far hotter than the water */
    for (int i = 0; i < 700; i++)
        sbx_step(&g_s, &in, ARC_DT);
    CHECK(sandbox_count(&g_s.world, EL_STEAM) > 20);            /* and it has been boiling */
    CHECK_EQ_INT(g_s.world.cells[149 * SBX_W + 140], EL_EMPTY); /* the heater did not set the room alight */
}

static void test_painting_every_element_is_safe(void) {
    sbx_init(&g_s, 3);
    for (int i = 0; i < sandbox_palette_count(); i++) {
        ArcadeInput in = idle();
        in.aim_x = slot_x(i);
        in.aim_y = slot_y(i);
        in.fire = in.fire_pressed = true;
        sbx_step(&g_s, &in, ARC_DT); /* pick it on the palette */
        in = idle();
        in.fire = in.fire_pressed = true;
        in.aim_x = (float)(40 + i * 10) * SBX_CELL;
        in.aim_y = 30.0f * SBX_CELL;
        for (int t = 0; t < 20; t++)
            sbx_step(&g_s, &in, ARC_DT);
    }
    for (int t = 0; t < 600; t++) {
        ArcadeInput in = idle();
        sbx_step(&g_s, &in, ARC_DT);
    }
    CHECK(sbx_score(&g_s) >= 0);
}

/* ---- the touch layout ---------------------------------------------------------------------------------- */

static void finger(bool down, bool landed, float x, float y) {
    ArcadeInput in = idle();
    in.fire = down;
    in.fire_pressed = landed;
    in.aim_x = x;
    in.aim_y = y;
    sbx_step(&g_s, &in, ARC_DT);
}

/* a finger lands on (x, y) and lifts again */
static void tap_at(float x, float y) {
    finger(true, true, x, y);
    finger(false, false, x, y);
}

static void tap_button(int button) {
    SbxRect r = sbx_touch_button_rect(button);
    tap_at(r.x + r.w / 2.0f, r.y + r.h / 2.0f);
}

static void init_touch(unsigned seed) {
    sbx_init(&g_s, seed);
    sbx_set_touch(&g_s, true);
}

static void test_touch_bar_layout_is_finger_sized_and_fits(void) {
    float prev_right = SBX_TB_X - 10.0f; /* so the first button may start at SBX_TB_X */
    for (int i = 0; i < SBX_BTN_COUNT; i++) {
        SbxRect r = sbx_touch_button_rect(i);
        CHECK(r.w >= 64.0f && r.h >= 64.0f); /* about 6 mm on a phone: a finger's pad */
        CHECK(r.x >= SBX_TB_X && r.x + r.w <= (float)ARC_SCREEN_W);
        CHECK(r.y >= (float)(SBX_PAL_Y - SBX_PAL_PAD) && r.y + r.h <= (float)ARC_SCREEN_H);
        CHECK(r.x - prev_right >= 10.0f); /* in order, and apart */
        prev_right = r.x + r.w;
        CHECK_EQ_INT(sbx_touch_button_at(r.x + r.w / 2.0f, r.y + r.h / 2.0f), i);
        CHECK_EQ_INT(sbx_touch_button_at(r.x, r.y), i);               /* the corner is inside */
        CHECK(sbx_touch_button_at(r.x + r.w, r.y + r.h / 2.0f) != i); /* the far edge is not */
    }
    SbxRect down = sbx_touch_button_rect(SBX_BTN_BRUSH_DOWN), up = sbx_touch_button_rect(SBX_BTN_BRUSH_UP);
    CHECK_NEAR(up.x - (down.x + down.w), SBX_TB_LABEL_W, 0.01); /* the brush size is written between them */
    CHECK_EQ_INT(sbx_touch_button_at(5.0f, 5.0f), SBX_BTN_NONE);
    CHECK_EQ_INT(sbx_touch_button_at(640.0f, 300.0f), SBX_BTN_NONE); /* the world is not a button */
    SbxRect e = sbx_touch_button_rect(SBX_BTN_ELEMENT);
    CHECK_EQ_INT(sbx_touch_button_at(e.x + e.w + 3.0f, e.y + e.h / 2.0f), SBX_BTN_NONE); /* a gap */
    CHECK(SBX_TB_X > 112.0f); /* clear of the Back button in the bottom left corner of a 16:9 screen */
}

static void test_touch_picker_has_a_big_chip_for_every_element(void) {
    int n = sandbox_palette_count();
    CHECK(n <= SBX_PICK_COLS * 5); /* five rows fit above the bar */
    for (int i = 0; i < n; i++) {
        SbxRect r = sbx_picker_slot_rect(i);
        CHECK(r.w >= 64.0f && r.h >= 64.0f);
        CHECK(r.x >= 0.0f && r.x + r.w <= (float)ARC_SCREEN_W);
        CHECK(r.y >= 0.0f && r.y + r.h <= (float)(SBX_PAL_Y - SBX_PAL_PAD)); /* over the world, not the bar */
        CHECK_EQ_INT(sbx_picker_slot_at(r.x + r.w / 2.0f, r.y + r.h / 2.0f), i);
        for (int j = i + 1; j < n; j++) {
            SbxRect q = sbx_picker_slot_rect(j);
            CHECK(r.x + r.w <= q.x || q.x + q.w <= r.x || r.y + r.h <= q.y || q.y + q.h <= r.y);
        }
    }
    SbxRect first = sbx_picker_slot_rect(0);
    CHECK_EQ_INT(sbx_picker_slot_at(first.x + first.w + 2.0f, first.y + 5.0f), -1); /* a gap */
    SbxRect spare = sbx_picker_slot_rect(n);
    CHECK_EQ_INT(sbx_picker_slot_at(spare.x + 5.0f, spare.y + 5.0f), -1); /* no chip after the last */
}

static void test_touch_element_button_opens_the_picker_and_a_chip_picks(void) {
    init_touch(1);
    sandbox_clear(&g_s.world);
    CHECK(g_s.touch && g_s.brush == SBX_TOUCH_BRUSH);
    tap_button(SBX_BTN_ELEMENT);
    CHECK(g_s.picker_open);
    int lava = sandbox_palette_index(EL_LAVA);
    SbxRect r = sbx_picker_slot_rect(lava);
    tap_at(r.x + r.w / 2.0f, r.y + r.h / 2.0f);
    CHECK(!g_s.picker_open);
    CHECK_EQ_INT(g_s.element, EL_LAVA);
    CHECK_EQ_INT(sbx_score(&g_s), 0); /* picking is not painting, though the chip lies over the world */
    CHECK(!g_s.painted);
}

static void test_touch_a_tap_beside_the_chips_only_closes_the_picker(void) {
    init_touch(1);
    sandbox_clear(&g_s.world);
    tap_button(SBX_BTN_ELEMENT);
    SbxRect first = sbx_picker_slot_rect(0);
    tap_at(first.x - 20.0f, first.y + 20.0f); /* the world to the left of the grid */
    CHECK(!g_s.picker_open && g_s.element == EL_SAND);
    CHECK_EQ_INT(sbx_score(&g_s), 0); /* and it did not paint */
    /* the ELEMENT button again, while open, closes it too */
    tap_button(SBX_BTN_ELEMENT);
    CHECK(g_s.picker_open);
    tap_button(SBX_BTN_ELEMENT);
    CHECK(!g_s.picker_open);
}

static void test_touch_a_press_on_the_ui_never_paints_even_when_dragged_into_the_world(void) {
    init_touch(1);
    sandbox_clear(&g_s.world);
    SbxRect b = sbx_touch_button_rect(SBX_BTN_THERMAL);
    finger(true, true, b.x + 5.0f, b.y + 5.0f);
    finger(true, false, 600.0f, 200.0f); /* the finger slides up into the world */
    finger(true, false, 610.0f, 210.0f);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
    finger(false, false, 610.0f, 210.0f);
    finger(true, true, 600.0f, 200.0f); /* a new touch on the world paints */
    CHECK(sbx_score(&g_s) > 0 && g_s.painted);
    /* a press in the gap between two buttons is the bar's too */
    sandbox_clear(&g_s.world);
    finger(false, false, 0.0f, 0.0f);
    SbxRect e = sbx_touch_button_rect(SBX_BTN_ELEMENT);
    finger(true, true, e.x + e.w + 4.0f, e.y + 20.0f);
    finger(true, false, 600.0f, 200.0f);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
}

static void test_touch_a_finger_that_slides_onto_a_button_does_not_press_it(void) {
    init_touch(1);
    SbxRect b = sbx_touch_button_rect(SBX_BTN_PAUSE);
    finger(true, true, 600.0f, 200.0f);
    finger(true, false, b.x + 5.0f, b.y + 5.0f);
    finger(false, false, b.x + 5.0f, b.y + 5.0f);
    CHECK(!g_s.paused);
}

static void test_touch_eraser_button_toggles_and_remembers_the_material(void) {
    init_touch(1);
    sbx_select(&g_s, sandbox_palette_index(EL_WATER));
    tap_button(SBX_BTN_ERASER);
    CHECK_EQ_INT(g_s.element, EL_EMPTY);
    tap_button(SBX_BTN_ERASER);
    CHECK_EQ_INT(g_s.element, EL_WATER); /* back to what was in use */
    /* pick a new material while erasing: the button goes back to that one, not to a stale one */
    tap_button(SBX_BTN_ERASER);
    sbx_select(&g_s, sandbox_palette_index(EL_OIL));
    tap_button(SBX_BTN_ERASER);
    CHECK_EQ_INT(g_s.element, EL_EMPTY);
    tap_button(SBX_BTN_ERASER);
    CHECK_EQ_INT(g_s.element, EL_OIL);
    /* with the eraser chosen from the picker and nothing remembered: sand */
    g_s.element = EL_EMPTY;
    g_s.element2 = EL_EMPTY;
    tap_button(SBX_BTN_ERASER);
    CHECK_EQ_INT(g_s.element, EL_SAND);
    /* and a finger on the world erases while it is on */
    sandbox_clear(&g_s.world);
    for (int x = 90; x < 110; x++)
        for (int y = 40; y < 60; y++)
            sandbox_set(&g_s.world, x, y, EL_STONE);
    int before = sbx_score(&g_s);
    tap_button(SBX_BTN_ERASER);
    finger(true, true, 100.0f * SBX_CELL, 50.0f * SBX_CELL);
    CHECK(sbx_score(&g_s) < before);
}

static void test_touch_brush_buttons_step_and_clamp(void) {
    init_touch(1);
    CHECK_EQ_INT(g_s.brush, SBX_TOUCH_BRUSH);
    tap_button(SBX_BTN_BRUSH_UP);
    CHECK_EQ_INT(g_s.brush, SBX_TOUCH_BRUSH + 1);
    tap_button(SBX_BTN_BRUSH_DOWN);
    tap_button(SBX_BTN_BRUSH_DOWN);
    CHECK_EQ_INT(g_s.brush, SBX_TOUCH_BRUSH - 1);
    for (int i = 0; i < 30; i++)
        tap_button(SBX_BTN_BRUSH_UP);
    CHECK_EQ_INT(g_s.brush, 12);
    for (int i = 0; i < 30; i++)
        tap_button(SBX_BTN_BRUSH_DOWN);
    CHECK_EQ_INT(g_s.brush, 0);
}

static void test_touch_thermal_and_pause_buttons_toggle(void) {
    init_touch(1);
    CHECK(!g_s.world.heat_view && !g_s.paused);
    tap_button(SBX_BTN_THERMAL);
    CHECK(g_s.world.heat_view);
    tap_button(SBX_BTN_THERMAL);
    CHECK(!g_s.world.heat_view);
    tap_button(SBX_BTN_PAUSE);
    CHECK(g_s.paused);
    unsigned t = g_s.ticks;
    finger(false, false, 0.0f, 0.0f);
    CHECK_EQ_INT(g_s.ticks, t); /* paused: the world stands still */
    tap_button(SBX_BTN_PAUSE);
    CHECK(!g_s.paused);
}

static void test_touch_clear_and_reset_need_a_second_tap(void) {
    init_touch(1);
    CHECK(sbx_score(&g_s) > 0); /* the starter scene */
    tap_button(SBX_BTN_CLEAR);
    CHECK(sbx_score(&g_s) > 0 && g_s.confirm == SBX_BTN_CLEAR); /* the first tap only asks */
    tap_button(SBX_BTN_CLEAR);
    CHECK_EQ_INT(sbx_score(&g_s), 0);
    CHECK_EQ_INT(g_s.confirm, SBX_BTN_NONE);

    /* the question times out */
    tap_button(SBX_BTN_RESET);
    CHECK(g_s.confirm == SBX_BTN_RESET && sbx_score(&g_s) == 0);
    for (int i = 0; i < SBX_CONFIRM_FRAMES + 2; i++)
        finger(false, false, 0.0f, 0.0f);
    CHECK_EQ_INT(g_s.confirm, SBX_BTN_NONE);
    tap_button(SBX_BTN_RESET);
    CHECK(sbx_score(&g_s) == 0); /* it asked again instead of resetting */
    tap_button(SBX_BTN_RESET);
    CHECK(sbx_score(&g_s) > 0); /* the starter scene is back */

    /* another button calls the question off, and the next tap on Clear only asks */
    tap_button(SBX_BTN_CLEAR);
    tap_button(SBX_BTN_THERMAL);
    CHECK_EQ_INT(g_s.confirm, SBX_BTN_NONE);
    tap_button(SBX_BTN_CLEAR);
    CHECK(sbx_score(&g_s) > 0 && g_s.confirm == SBX_BTN_CLEAR);
    /* arming one button and tapping the other does not run either */
    tap_button(SBX_BTN_RESET);
    CHECK(sbx_score(&g_s) > 0 && g_s.confirm == SBX_BTN_RESET);
}

static void test_touch_painting_in_the_world_uses_the_finger_sized_brush(void) {
    init_touch(1);
    sandbox_clear(&g_s.world);
    finger(true, true, 100.0f * SBX_CELL, 20.0f * SBX_CELL);
    int small = sbx_score(&g_s);
    CHECK(small > 0 && g_s.painted);
    init_touch(1);
    sandbox_clear(&g_s.world);
    g_s.brush = 3; /* the desktop's */
    finger(true, true, 100.0f * SBX_CELL, 20.0f * SBX_CELL);
    CHECK(sbx_score(&g_s) < small); /* the touch brush paints more under one finger */
    sbx_set_touch(&g_s, false);
    CHECK(!g_s.touch && g_s.brush == 3);
}

static void test_touch_mode_ignores_the_right_button_on_the_bar(void) {
    init_touch(1);
    ElementId before = g_s.element2;
    ArcadeInput in = idle();
    in.alt = in.alt_pressed = true;
    in.aim_x = sbx_touch_button_rect(SBX_BTN_THERMAL).x + 10.0f;
    in.aim_y = SBX_TB_Y + 10.0f;
    sbx_step(&g_s, &in, ARC_DT);
    CHECK_EQ_INT(g_s.element2, before); /* the desktop palette's right-click means nothing on the bar */
}

static void test_touch_monkey_is_safe(void) {
    init_touch(3);
    ArcadeMonkey m;
    arcade_monkey_init(&m, 11);
    for (int i = 0; i < 4000; i++) {
        ArcadeInput in;
        arcade_monkey_next(&m, &in);
        sbx_step(&g_s, &in, ARC_DT);
        CHECK(g_s.brush >= 0 && g_s.brush <= 12);
        CHECK(sandbox_palette_index(g_s.element) >= 0 || g_s.element == EL_EMPTY);
        CHECK(g_s.confirm == SBX_BTN_NONE || g_s.confirm == SBX_BTN_CLEAR || g_s.confirm == SBX_BTN_RESET);
        CHECK(g_s.confirm_t >= 0 && g_s.confirm_t <= SBX_CONFIRM_FRAMES);
    }
}

int main(void) {
    RUN(test_init_and_idle_stepping);
    RUN(test_select_element_and_paint);
    RUN(test_clear_pause_and_brush);
    RUN(test_monkey_is_safe);
    RUN(test_palette_geometry);
    RUN(test_click_on_palette_selects_without_painting);
    RUN(test_a_run_counts_only_once_the_player_painted);
    RUN(test_cannot_paint_through_the_panel);
    RUN(test_right_mouse_erases_by_default);
    RUN(test_right_click_on_a_slot_sets_the_second_element);
    RUN(test_left_and_right_buttons_paint_their_own_element);
    RUN(test_x_swaps_the_two_elements);
    RUN(test_number_keys_pick_the_first_row);
    RUN(test_bracket_keys_and_wheel_cycle_and_wrap);
    RUN(test_starter_scene_and_reset);
    RUN(test_hover_probe_reports_element_and_temperature);
    RUN(test_thermal_view_key_toggles);
    RUN(test_the_starter_kettle_heats_and_boils);
    RUN(test_painting_every_element_is_safe);
    RUN(test_touch_bar_layout_is_finger_sized_and_fits);
    RUN(test_touch_picker_has_a_big_chip_for_every_element);
    RUN(test_touch_element_button_opens_the_picker_and_a_chip_picks);
    RUN(test_touch_a_tap_beside_the_chips_only_closes_the_picker);
    RUN(test_touch_a_press_on_the_ui_never_paints_even_when_dragged_into_the_world);
    RUN(test_touch_a_finger_that_slides_onto_a_button_does_not_press_it);
    RUN(test_touch_eraser_button_toggles_and_remembers_the_material);
    RUN(test_touch_brush_buttons_step_and_clamp);
    RUN(test_touch_thermal_and_pause_buttons_toggle);
    RUN(test_touch_clear_and_reset_need_a_second_tap);
    RUN(test_touch_painting_in_the_world_uses_the_finger_sized_brush);
    RUN(test_touch_mode_ignores_the_right_button_on_the_bar);
    RUN(test_touch_monkey_is_safe);
    return TEST_SUMMARY();
}
