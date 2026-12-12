<!-- FOR AI AGENTS - Human readability is a side effect, not a goal -->
<!-- Managed by agent: keep sections and order; edit content, not structure -->
<!-- Last updated: 2026-11-26 | Last verified: 2026-11-08 -->

# AGENTS.md

**Precedence:** the **closest `AGENTS.md`** to the files you're changing wins. Root holds global defaults only.

arCade: a hub plus a collection of small games in **plain C99** drawn with **raylib 6.2** (pinned). University project (Dasar Pemrograman): keep code simple and procedural.

## Commands
> Source: `CMakePresets.json`, `.github/workflows/*.yml`, `tools/`. Windows: use Git Bash or MSYS2 for `bash`; the exe is `arCade.exe`.

| Task | Command | ~Time |
|------|---------|-------|
| Build + test, no raylib (use this first) | `cmake --preset logic && cmake --build --preset logic && ctest --preset logic` | ~5s |
| Test one game | `ctest --preset logic -R "^echo_maze\."` | ~1s |
| Format (CI pins clang-format 18.1.8) | `bash tools/format.sh` (`--check` to verify) | ~2s |
| Repo rules (game contract, portability) | `bash tools/check_repo.sh` | ~1s |
| Full build (downloads raylib once) | `cmake --preset dev && cmake --build --preset dev` | ~2 min first |
| Run the hub | `build/dev/bin/arCade` | - |
| Headless smoke of every game + PNGs | `cmake --preset headless && cmake --build --preset headless && build/headless/bin/arCade --smoke all --frames 300 --out smoke-out` | ~1 min |
| Android .apk (needs the NDK + SDK, docs/ANDROID.md) | `cmake --preset android-arm64 && cmake --build --preset android-arm64 && bash tools/build_apk.sh --help` | CI |
| Sanitizers (Linux/macOS) | `cmake --preset asan && cmake --build --preset asan && ctest --preset asan` | ~30s |
| New game | `cmake -DID=my_game -DTITLE="My Game" -DOWNER="Name" -P tools/new_game.cmake` | ~1s |
| Convert MIDI songs for Beat Dodge & Catch | `bash tools/songs/build_songs.sh` | ~2s |
| Next version preview | `bash tools/next_version.sh` | ~1s |
| Script tests | `bash tools/tests/test_next_version.sh && bash tools/tests/test_new_game.sh` | ~30s |

> If commands fail, check `docs/DEVELOPMENT.md` (toolchain setup) or ask the user.

## Response Style
- Answer first, elaborate only if needed. No filler openers.
- When asked to explain code, use plain language and name the course concept (see `docs/REPORT_GUIDE.md`).

## Workflow
1. **Before coding**: read the nearest `AGENTS.md` and the game's `GAME.md`; copy a Golden Sample.
2. **Logic first**: write rules in pure C with a unit test, run `ctest --preset logic`, only then draw it.
3. **Before committing**: `bash tools/format.sh`, `bash tools/check_repo.sh`, logic tests. Run the full build if you touched `core/`, `app/` or a `*_game.c`.
4. **Before claiming done**: paste the command output as evidence. Never say "should work" without running it.

## File Map
```
core/include/arcade/  pure-C headers (game.h = contract, input.h, rng.h, mathx.h, leaderboard.h, assets.h, sandbox.h, ...); gfx.h = raylib helpers
core/src/             pure-C implementations (unit-tested)      core/gfx/  raylib helpers (window, loop, drawing)
app/                  hub: main.c (CLI + state machine), screens.c (menu, leaderboard), backdrop.c (live Synthwave City or sand), smoke.c
games/<id>/           one game, ON THE HUB MENU: <id>_logic.[ch] (pure) + <id>_game.c (raylib) + tests/ + GAME.md + AGENTS.md
deferred/             empty parking lot: a game moved here is still built, tested and smoke-tested but not on the menu until `arCade --all` (docs/DEFERRED.md)
android/               manifest + icon of the Android .apk (no Gradle, no Java: docs/ANDROID.md)
games/_template/      source of `tools/new_game.cmake` (placeholders @ID@ @TITLE@ @OWNER@; never compiled directly)
cmake/                helpers: arcade_add_game(), registry generator, raylib fetch, warnings, MinGW toolchain
tools/                new_game.cmake, next_version.sh, check_repo.sh, format.sh, gen_raylib_subset.sh, tests/
tests/                arcade_test.h (tiny test framework) + core unit tests
docs/                 DEVELOPMENT, ARCHITECTURE, RELEASING, REPORT_GUIDE, ADDING_A_GAME, SANDBOX, raylib_subset (generated)
assets/               compiled INTO the executable (beatmaps/, fonts/, gritty_golf/): a release is one single file   .github/  CI + release workflows
```

## Golden Samples (follow these patterns)
| For | Reference | Key patterns |
|-----|-----------|--------------|
| New game from scratch | `games/_template/` | logic/front-end split, REQUIRED loop calls, tests |
| Recursion + generator tests | `games/echo_maze/` | `carve()`, "every level of many seeds is a solvable perfect maze" test, BFS path helpers shared with the tests |
| Deterministic replay | `games/ghost_loop/` | fixed steps, shared `move_actor()` |
| Turn-based + algorithms | `games/sort_it/` | `core/sortlib`, optimal-play test |
| Big static state + engine reuse | `games/sandbox/` | `static` state, `core/sandbox` |
| File parsing with validation | `games/beat_dodge/beat_dodge_logic.c` | `bd_song_load` rejects bad input |
| Wrapping a third-party engine | `games/gritty_golf/` | vendored `gg/` + pure adapter, `gg/VENDORED.md` patch list |

## Utilities (check before creating new)
| Need | Use | Location |
|------|-----|----------|
| Random numbers (never `rand()`) | `Rng`, `rng_range`, `rng_float` | `core/include/arcade/rng.h` |
| 2D math, collisions | `Vec2`, `vec2_*`, `arc_circles_overlap`, `ARC_PI` (no `M_PI`) | `mathx.h`, `common.h` |
| Portrait 480 x 684 playfield, pointer mapping | `ARC_PF_*`, `arc_pf_from_screen`, `arc_pf_contains` | `playfield.h` |
| Font, sound, texture or song file from `assets/` | `arc_asset_load(ctx->assets_dir, "fonts/x.ttf")`, `arc_asset_release` | `assets.h` |
| Safe strings | `arc_strlcpy`, `arc_stricmp` | `str.h` |
| Input in logic + tests | `ArcadeInput`, `ArcadeMonkey` | `input.h` |
| Particles, screen shake | `fx_burst`, `shake_start` | `fx.h` |
| High scores, sorting, search | `lb_*`, `sort_*` | `leaderboard.h`, `sortlib.h` |
| Falling sand | `sandbox_*` | `sandbox.h` |
| MIDI files, synthesised music | `midi_load`, `synth_render`, `tools/midi2beatmap` | `midi.h`, `synth.h`, `docs/SONGS.md` |
| Drawing, HUD, glow, audio tone | `gfx_*`, `arcade_*` | `gfx.h` (front-ends only) |
| Window of any size / full screen (scale, bounds, scissor, 3D scenes) | `arcade_frame_begin`, `arcade_view_bounds`, `arcade_scissor_begin`, `arcade_native_begin/end`, `gfx_band`, `gfx_fill_below` | `gfx.h`, `view.h` (pure math) |

## Heuristics (quick decisions)
| When | Do |
|------|-----|
| Need randomness in game logic | `Rng` seeded from `ctx->seed` |
| Need a key that `ArcadeInput` lacks | use `in->typed` (ASCII) or extend `ArcadeInput` + `arcade_poll` + monkey together (ask first) |
| Large struct (> ~50 KB) | `static` storage in `*_game.c`, never a local |
| raylib function unsure | `docs/raylib_subset.md`, else `build/<preset>/_deps/raylib-src/src/raylib.h` (6.x differs from 5.x) |
| Need file/network/OS API | don't: standard C only |
| Need the network | not in games or core: only the hub, through `app/net_curl.c` (libcurl, optional via `ARCADE_ONLINE`; releases build it in statically, `ARCADE_ONLINE_BUNDLE_CURL`; on Android with mbedTLS and certificates compiled in, `ARCADE_CURL_TLS`); the protocol and retries are plain C in `core/src/lbnet.c` |
| Need a data file (image, sound, text) | put it in `assets/` and read it with `arc_asset_load` (it is compiled into the exe) |
| Adding dependency | Ask first |

## Key Decisions
- Strict `-std=c99 -Wall -Wextra -Wpedantic -Werror`; no VLAs, no `conio.h`, no `system()`, no C++.
- Game logic never includes raylib (`ARCADE_LOGIC_ONLY` preset proves it) so it is unit-tested and smoke-tested headless.
- Games are discovered automatically from `games/<id>/` and `deferred/<id>/` (no shared file to edit). Every game lives in `games/`, so the menu lists all of them from the start: when `deferred/` holds nothing the hub opens the whole list at once. Which folder a game sits in still decides whether the menu lists it; moving the folder is the only change needed (ids, scores and CI stay the same). See `docs/DEFERRED.md`.
- Versions: git tags + Conventional Commits (`tools/next_version.sh`); workflows never commit.

## Boundaries

### Always Do
- Use Conventional Commits: `feat(scope): ...` (minor), `fix: ...` (patch), `feat!: ...` (major). The merge commit title decides the release version bump.
- Add a unit test for every new rule; keep `GAME.md` (pseudocode, flowchart, concept table) in sync.
- Keep code beginner-readable: small functions, comments on non-obvious lines, course concepts only (see `docs/REPORT_GUIDE.md`).

### Ask First
- Changing `GameContext`, `GameDef`, `ArcadeInput` or `arcade_*` loop functions (affects every game)
- Adding a dependency, bumping raylib (`ARCADE_RAYLIB_TAG`), editing `.github/workflows/`
- Renaming/removing a game or changing leaderboard file format (breaks saved scores)

### Never Do
- Include `raylib.h` / `arcade/gfx.h` from `*_logic.*`, `core/src`, or tests
- Use `rand()`, `time()`, `M_PI`, VLAs, POSIX/Windows-only APIs in shared code
- Open a file of `assets/` with `fopen()`/`LoadTexture(path)`/`LoadSound(path)` (the game is one single file: use `arc_asset_load`)
- Call `DrawText()`/`MeasureText()` (use `gfx_text()`/`gfx_text_width()`: they apply the project font, Poiret One)
- Call `BeginDrawing()`/`EndDrawing()` in a game (use `arcade_frame_begin()`/`arcade_frame_end()`); skip `arcade_loop_begin(ctx)`
- Use window pixels in a game (`GetScreenWidth()`, `BeginScissorMode()`): the canvas is scaled to the window for you
- Commit `build/`, `scores.txt`, `state.txt`, secrets; push directly to `main`; edit generated files (`build/**/generated`, `docs/raylib_subset.md`)

## Codebase State
- 18 games run and are unit-tested, all in `games/` and all on the hub menu from the start (`deferred/` is an empty parking lot, see `docs/DEFERRED.md`): `beat_dodge` (Dodge and Catch modes), `different_color`, `gritty_golf`, `loop_lap` and 14 more. `games/synthwave_city` is also the hub's live backdrop (`app/backdrop.c` runs it as a guest behind the menu, through `synthwave_city_session.h`), so that folder must exist. `gritty_golf` is a complete vendored game (25 levels) wrapped by an adapter; `different_color`, `loop_lap` and most of the others are complete ports of rules from the sibling project `simple-games`, and `games/synthwave_city` is a C port (bit-exact city plan and song) of the MIT-licensed web project Synthwave_City (see `THIRD_PARTY_NOTICES.md`); no placeholders are left: `games/time_shooter`, `games/absorb_grow` and `games/echo_maze`, the last three, were overhauled into full games (see their `GAME.md`); the few `TODO(<owner>)` comments (`grep -rn "TODO(" games core app`) are small future improvements, not missing mechanics.
- Not verified locally: Windows MSVC build and native Windows runs (CI job `windows-msvc` is non-blocking until green once); the Android build outside CI (CI compiled it with the real NDK and the owner confirmed the app, Online tab over mbedTLS, and accelerometer controls on a phone; this sandbox cannot, and the newest touch schemes and the OpenGL ES 3.0 GPU city are unit/smoke-tested only (`tools/check_es3.sh` runs the ES 3.0 path on Mesa) and the Online tab over mbedTLS is also tested locally against a test server (`tools/tests/test_online_tls.sh`); see `docs/ANDROID.md`).

## Terminology
| Term | Means |
|------|-------|
| logic / front-end | pure `*_logic.c` rules vs raylib `*_game.c` drawing loop |
| step | one fixed `ARC_DT` (1/60 s) update of game logic |
| monkey | reproducible random `ArcadeInput` for tests and smoke runs |
| smoke run | `arCade --smoke`: scripted input, bounded frames, PNG screenshots |

## Scoped AGENTS.md (MUST read when working in these directories)
| Directory | File |
|-----------|------|
| `core/` | [core/AGENTS.md](./core/AGENTS.md) |
| `games/` | [games/AGENTS.md](./games/AGENTS.md) (the game contract) |
| `games/<id>/` | [absorb_grow](./games/absorb_grow/AGENTS.md), [beat_dodge](./games/beat_dodge/AGENTS.md), [bw_reflex](./games/bw_reflex/AGENTS.md), [different_color](./games/different_color/AGENTS.md), [echo_maze](./games/echo_maze/AGENTS.md), [ghost_loop](./games/ghost_loop/AGENTS.md), [gritty_golf](./games/gritty_golf/AGENTS.md), [laser_mirrors](./games/laser_mirrors/AGENTS.md), [loop_lap](./games/loop_lap/AGENTS.md), [master_juggler](./games/master_juggler/AGENTS.md), [new_star](./games/new_star/AGENTS.md), [post_it](./games/post_it/AGENTS.md), [sandbox](./games/sandbox/AGENTS.md), [sort_it](./games/sort_it/AGENTS.md), [spike_dart](./games/spike_dart/AGENTS.md), [synthwave_city](./games/synthwave_city/AGENTS.md), [time_shooter](./games/time_shooter/AGENTS.md), [tower_stacker](./games/tower_stacker/AGENTS.md) |
| `.github/` | [.github/AGENTS.md](./.github/AGENTS.md) |

> **Agents**: when you read or edit files in a listed directory, load its AGENTS.md first.

## When instructions conflict
The nearest `AGENTS.md` wins. Explicit user prompts override files.
