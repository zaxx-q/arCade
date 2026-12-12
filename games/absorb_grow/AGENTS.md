<!-- Managed by agent: keep sections and order; edit content, not structure. Last updated: 2026-12-03 -->

# AGENTS.md - Absorb and Grow (`absorb_grow`)

Scope: this folder only. Repo rules: `../../AGENTS.md`. Game contract: `../AGENTS.md`. Design brief: `GAME.md`. Owner: Member 6

## Overview
Endless plane, zoom camera, 5 stages: swallow the small, avoid the big, and every new stage brings a bigger blob (APEX; the MAW in the last stage, swallow it to win). Six blob kinds, spikes, dash, chain. Rules and status: `GAME.md`.

## Key Files
- `absorb_grow_logic.[ch]`: pure rules (no raylib), state struct, `init/step/is_over/score` and small pure helpers the front-end shares (`absorb_grow_zoom`, `_view_radius`, `_relation`, `_stage_of`, `_find` ...)
- `absorb_grow_game.c`: raylib loop + zoom camera + drawing + juice (particles, popups, banners, synthesised sounds) + `game_absorb_grow_def`
- `tests/test_absorb_grow.c`: unit tests (logic only)

## Setup & environment
`cmake --preset logic` needs no raylib. To play: `cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade`.

## Build & tests
- `cmake --build --preset logic && ctest --preset logic -R "^absorb_grow\."`
- Smoke run (headless build): `build/headless/bin/arCade --smoke absorb_grow --frames 300 --out smoke-out`

## Code style & conventions
- "Who swallows whom" lives in ONE place: `absorb_grow_relation()` (the `1.1x` margin). The logic's `interact`/`update_blob` and the front-end's colours all call it; never write `r > b->r * 1.1f` anywhere else, or the colours start to lie.
- The area formula (`r = sqrt(r^2 + 0.7 b.r^2)`, in `swallow`) is the only way to grow; never `r += b->r`.
- Blobs are made relative to the player's radius (`fill_blob`/`roll_blob`): do not spawn at a fixed size or the game stops scaling. They appear on a ring just outside the view (`ring_position`) and are recycled when far or sub-pixel; APEX and MAW are moved back to the ring, never deleted.
- Only spikes and the dash cost can reduce the player's radius, and never below `AG_START_R` (a test checks this); changing that rule needs a `GAME.md` update.
- Speed is in world units: `absorb_grow_speed(r)` divides by the zoom so the speed on screen stays about the same. Blob steering uses `agility`, always below 1.0 (you can outrun everything; a test checks it).
- The world is endless: no clamping to the screen. World coordinates grow to hundreds of thousands: keep them `float`, never `int`.
- Front-end reacts to the event counters (`absorb_events`/`last_absorb`, `hurt_events`, `stage_events`, `dash_events`); a new kind of event needs its counter in the logic and one branch in `react()`.
- Use `tri()`/`draw_shape()` (triangles) for filled shapes, not `DrawPoly`: the headless software renderer does not paint `DrawPoly`'s fill.
- Test: `ctest --preset logic -R "^absorb_grow\."`
- Follow the game contract in `../AGENTS.md` (loop pattern, determinism, fixed arrays, `finished` semantics).

## Security & safety
- Only write under `ctx->data_dir`; read assets from `ctx->assets_dir`; validate any file you parse.

## PR/commit checklist
- [ ] New rule has a unit test; `GAME.md` pseudocode, flowchart and concept table still match the code
- [ ] `bash tools/format.sh`, `bash tools/check_repo.sh` and the game's tests are clean

## Examples
- Good: `s->r = sqrtf(s->r * s->r + 0.7f * b->r * b->r);` (areas add up)
- Bad: `s->r += b->r;` (radii do not add: balance breaks)

## When stuck
Read `GAME.md` (Implementation steps), copy a pattern from the nearest Golden Sample in the root `AGENTS.md`, run the monkey test to find crashes.
