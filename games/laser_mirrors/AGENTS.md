<!-- Managed by agent: keep sections and order; edit content, not structure. Last updated: 2026-11-08 -->

# AGENTS.md - Laser Mirrors (`laser_mirrors`)

Scope: this folder only. Repo rules: `../../AGENTS.md`. Game contract: `../AGENTS.md`. Design brief: `GAME.md`. Owner: Member 3

## Overview
Rotate mirrors so the beam hits every target. Rules and status: `GAME.md`.

## Key Files
- `laser_mirrors_logic.[ch]`: pure rules (no raylib), state struct, `init/step/is_over/score`
- `laser_mirrors_game.c`: raylib loop + drawing + `game_laser_mirrors_def`
- `tests/test_laser_mirrors.c`: unit tests (logic only)

## Setup & environment
`cmake --preset logic` needs no raylib. To play: `cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade`.

## Build & tests
- `cmake --build --preset logic && ctest --preset logic -R "^laser_mirrors\."`
- Smoke run (headless build): `build/headless/bin/arCade --smoke laser_mirrors --frames 300 --out smoke-out`

## Code style & conventions
- Directions are 0=right, 1=down, 2=left, 3=up. `'/'` maps `d -> 3 - d`, `'\'` maps `d -> d ^ 1`. Keep these identities in one place (`trace`).
- Load boards with `laser_mirrors_load_level()` / `laser_mirrors_load_rows()` (the emitter is a `>` `v` `<` `^` character in the level text, normally on the board edge facing in).
- Always call `laser_mirrors_recompute()` after changing any tile; never edit `beam[][]` or `lit[][]` by hand.
- Levels live in the `k_levels` table (name, hint, `par`, 8 rows of 14 characters). Every level must start unsolved, have exactly ONE solution and a `par` equal to the true minimum number of clicks: `tests/test_laser_mirrors.c` checks all of this with `laser_mirrors_solve()`, so adding a level means adding a table entry and raising `LM_LEVEL_COUNT`, and the existing tests cover it. At most `LM_MAX_ROT` rotatable mirrors per level (the solver tries every combination).
- The visited-bit check in `trace` is what prevents infinite loops: do not remove it.
- Touch (Android): `TOUCH_SCHEME_POINTER` (a tap on a mirror; a stick would cover the board's corner) and one soft key, `arcade_touch_keys("R")`, which arrives as `ArcadeInput.typed`. A 16:9 screen puts the soft key over a sliver of the board's right edge; a wider one puts it beside the board.
- Test: `ctest --preset logic -R "^laser_mirrors\."`
- Follow the game contract in `../AGENTS.md` (loop pattern, determinism, fixed arrays, `finished` semantics).

## Security & safety
- Only write under `ctx->data_dir`; read assets from `ctx->assets_dir`; validate any file you parse.

## PR/commit checklist
- [ ] New rule has a unit test; `GAME.md` pseudocode, flowchart and concept table still match the code
- [ ] `bash tools/format.sh`, `bash tools/check_repo.sh` and the game's tests are clean

## Examples
- Good: `laser_mirrors_toggle(s, tx, ty);` which re-traces the beam
- Bad: `s->beam[y][x] |= 1;` written by hand

## When stuck
Read `GAME.md` (Implementation steps), copy a pattern from the nearest Golden Sample in the root `AGENTS.md`, run the monkey test to find crashes.
