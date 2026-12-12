<!-- Managed by agent: keep sections and order; edit content, not structure. Last updated: 2026-12-04 -->

# AGENTS.md - Echo Maze (`echo_maze`)

Scope: this folder only. Repo rules: `../../AGENTS.md`. Game contract: `../AGENTS.md`. Design brief: `GAME.md`. Owner: Member 2

## Overview
Pitch-black maze, 6 levels, navigated by sonar pings that cost battery charges and that blind hunters can hear (they run to the ping). Lives, batteries in dead ends, map memory. Rules and status: `GAME.md`.

## Key Files
- `echo_maze_logic.[ch]`: pure rules (no raylib), state struct, `init/step/is_over/score`, the level table `k_levels`, and small pure helpers the front-end and tests share (`echo_maze_level_def`, `_begin_level`, `_tile_center`, `_tile_of`, `_is_wall`, `_los_clear`, `_path_distance`, `_hunter_audible`)
- `echo_maze_game.c`: raylib loop + drawing + juice (ripples, popups, banners, heartbeat, synthesised sounds) + `game_echo_maze_def`
- `tests/test_echo_maze.c`: unit tests (logic only)

## Setup & environment
`cmake --preset logic` needs no raylib. To play: `cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade`.

## Build & tests
- `cmake --build --preset logic && ctest --preset logic -R "^echo_maze\."`
- Smoke run (headless build): `build/headless/bin/arCade --smoke echo_maze --frames 300 --out smoke-out`

## Code style & conventions
- `EM_W` and `EM_H` (the biggest maze) and every `mw`/`mh` in `k_levels` must stay ODD and at most 31 x 17 (the carving lattice uses odd coordinates); the border tiles stay walls. A level only uses the top-left `mw x mh` corner of the grids.
- Generation is recursive (`carve`, over the `mw x mh` rectangle): keep recursion depth bounded by the lattice size; never recurse per frame. The exit is the tile with the longest path from the start (BFS), so every level is solvable.
- The wall grid is the single source of truth for collision, line of sight, hunter paths (`bfs`) and drawing.
- The sonar decides WHICH walls light up in `wall_hit_distance` (sample points just outside each floor-facing face and corner, nearest clear sight line wins) when the ping starts; `advance_ping` only compares that distance with the growing radius. Do not go back to one ray to the tile centre: it misses corridor walls seen at a slant.
- Hunters measure distance by PATH (`pdist`, `bfs`), never straight lines: hearing a ping (`EM_HEAR_TILES`), noticing you (`EM_NOTICE_TILES`), footsteps (`echo_maze_hunter_audible`) and giving up (`EM_GIVE_UP_*`). They have no vision. Their speeds are multiplied by the level's `hunter_speed`.
- Randomness only from `s->rng` (maze, batteries, hunters); time only from `dt`.
- The front-end reacts to the event counters (`ping_events`, `denied_events`, `battery_events`, `caught_events`, `level_events`, each hunter's `steps`); a new kind of event needs its counter in the logic and one branch in `react()`.
- Use triangles/lines/circles for filled shapes, not `DrawPoly`: the headless software renderer does not paint `DrawPoly`'s fill.
- `tests/test_echo_maze.c` checks that every level of many seeds gives a connected perfect maze with the exit at the deepest tile: run it after touching `carve` or `k_levels`. A new rule needs its own test (no `CHECK` inside helper functions: `CHECK` returns from a void test).
- Test: `ctest --preset logic -R "^echo_maze\."`
- Follow the game contract in `../AGENTS.md` (loop pattern, determinism, fixed arrays, `finished` semantics).

## Security & safety
- Only write under `ctx->data_dir`; read assets from `ctx->assets_dir`; validate any file you parse.

## PR/commit checklist
- [ ] New rule has a unit test; `GAME.md` pseudocode, flowchart and concept table still match the code
- [ ] `bash tools/format.sh`, `bash tools/check_repo.sh` and the game's tests are clean

## Examples
- Good: `carve(s, nx, ny)`: recursion on the odd-coordinate lattice
- Good: `int d = s->pdist[h->ty][h->tx]; if (d <= EM_HEAR_TILES) ...` (hunters hear along the maze path)
- Bad: `#define EM_W 30` or an even `mw` in `k_levels` (even size breaks the generator)
- Bad: `vec2_dist(hunter, player) < 100` for hearing or noticing (a wall can be in between)

## When stuck
Read `GAME.md` (Implementation steps), copy a pattern from the nearest Golden Sample in the root `AGENTS.md`, run the monkey test to find crashes.
