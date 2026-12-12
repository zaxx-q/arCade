<!-- Managed by agent: keep sections and order; edit content, not structure. Last updated: 2026-12-03 -->

# AGENTS.md - Time Shooter (`time_shooter`)

Scope: this folder only. Repo rules: `../../AGENTS.md`. Game contract: `../AGENTS.md`. Design brief: `GAME.md`. Owner: Member 1

## Overview
Time only moves when you move; Space (Stasis) freezes it completely. Four enemy kinds, waves, ammo, pickups, shield, combo. Rules and status: `GAME.md`.

## Key Files
- `time_shooter_logic.[ch]`: pure rules (no raylib), state struct, `init/step/is_over/score` and small pure helpers (`time_shooter_ease_scale`, `_wave_def`, `_enemy_radius` ...)
- `time_shooter_game.c`: raylib loop + drawing + juice (particles, popups, synthesised sounds) + `game_time_shooter_def`
- `tests/test_time_shooter.c`: unit tests (logic only)

## Setup & environment
`cmake --preset logic` needs no raylib. To play: `cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade`.

## Build & tests
- `cmake --build --preset logic && ctest --preset logic -R "^time_shooter\."`
- Smoke run (headless build): `build/headless/bin/arCade --smoke time_shooter --frames 300 --out smoke-out`

## Code style & conventions
- The player always moves in REAL time (`dt`); everything else uses `wdt = dt * time_scale`. Any new moving thing (enemy, bullet, pickup timer, combo timer) must use `wdt`, or the "time freezes" hook breaks. The deliberate real-time exceptions: banner/intermission timers, `invuln`, `stasis_left`, `cooldown`, `burst`, and the spawn clock (`max(wdt, dt * 0.25)`, stopped in Stasis: the anti-camping rule, covered by a test).
- `time_scale` is eased (`time_shooter_ease_scale`), snaps to exactly 1.0 / `TS_IDLE_SCALE`, and is exactly 0 in Stasis. Do not write it directly anywhere else.
- The player contact check runs every step, even at `wdt = 0`: the player walks in real time, so a frozen enemy is still deadly.
- Arrays are fixed-size (`TS_MAX_*`); never allocate. A full array means "skip the spawn / skip the shot".
- The front-end reacts to the event counters (`kills`, `hit_events`, `pickup_events`, `wave_events`, ...) and the `last_*` fields; when you add a new kind of event, add its counter in the logic and one branch in `react()`.
- Radii and hp per kind come from `time_shooter_enemy_radius/_hp` (the front-end uses them too); `TS_DASH_LENGTH` must equal dash time x dash speed (a test checks it).
- Use `fill_poly()` (not `DrawPoly`) for filled polygons: the headless software renderer does not paint `DrawPoly`'s fill.
- Test: `ctest --preset logic -R "^time_shooter\."`
- Follow the game contract in `../AGENTS.md` (loop pattern, determinism, fixed arrays, `finished` semantics).

## Security & safety
- Only write under `ctx->data_dir`; read assets from `ctx->assets_dir`; validate any file you parse.

## PR/commit checklist
- [ ] New rule has a unit test; `GAME.md` pseudocode, flowchart and concept table still match the code
- [ ] `bash tools/format.sh`, `bash tools/check_repo.sh` and the game's tests are clean

## Examples
- Good: `e->pos = vec2_add(e->pos, vec2_scale(dir, e->speed * wdt));` (world time)
- Bad: the same line with `dt`: enemies would move while the player stands still

## When stuck
Read `GAME.md` (Implementation steps), copy a pattern from the nearest Golden Sample in the root `AGENTS.md`, run the monkey test to find crashes.
