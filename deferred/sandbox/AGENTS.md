<!-- Managed by agent: keep sections and order; edit content, not structure. Last updated: 2026-11-26 -->

# AGENTS.md - Sandbox (`sandbox`)

Scope: this folder only. Repo rules: `../../AGENTS.md`. Game contract: `../AGENTS.md`. Design brief: `GAME.md`. Owner: Leader

## Overview
Falling-sand toy on the shared `core/sandbox` engine (also animates the hub background). Score = cells filled when the player leaves with Esc, recorded like any other game (a run in which nothing was painted records nothing: `sbx_painted`). Rules and status: `GAME.md`.

## Key Files
- `sandbox_logic.[ch]`: pure rules (no raylib), state struct, palette geometry, `init/step/is_over/score`
- `sandbox_game.c`: raylib loop + drawing (palette, brush ring, HUD, hover temperature label) + `game_sandbox_def`
- `tests/test_sandbox.c`: unit tests (logic only)
- Engine (not in this folder): `core/src/sandbox*.c`; how it works and how to add an element: `../../docs/SANDBOX.md`

## Setup & environment
`cmake --preset logic` needs no raylib. To play: `cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade`.

## Build & tests
- `cmake --build --preset logic && ctest --preset logic -R "^sandbox\."`
- Smoke run (headless build): `build/headless/bin/arCade --smoke sandbox --frames 300 --out smoke-out`
- Keys handled here: `0`-`9`, `[` `]`, wheel (first element), `X` (swap the two elements), `+`/`-`, `T` (thermal view), `C`, `R`, Space. Mouse: left paints `element`, right paints `element2` (the eraser until a palette slot is right-clicked). The hover temperature comes from `sbx_probe` (pure) and is drawn in `sandbox_game.c`.

## Code style & conventions
- Function prefix is `sbx_` (NOT `sandbox_`): `sandbox_*` belongs to the core engine.
- Touch (Android): `sandbox_game.c` calls `sbx_set_touch(&s, arcade_touch_ui())` and asks `TOUCH_SCHEME_POINTER`. In touch mode the 40-slot palette (2 mm tall under a finger) becomes a bar of big buttons plus a picker grid; all of its geometry (`sbx_touch_button_rect`, `sbx_picker_slot_rect`) and behaviour (`touch_press`, `press_button`, the two-tap CLEAR / RESET) are pure logic in `sandbox_logic.c`, and the front-end draws exactly those rectangles. A press that starts on the UI never paints (`pal_hold`). The desktop path must not change: `s->touch` is false there.
- The world struct is ~400 KB: keep it `static`, never a local variable.
- New elements are added in `core/` (enum + `k_elements` row + `k_thermal` row + rule + test), not here; the palette, `[` `]`, wheel and clicks pick them up by themselves. This folder only maps input to elements.
- Test: `ctest --preset logic -R "^sandbox\."` (also `core.sandbox` for the engine).
- Follow the game contract in `../AGENTS.md` (loop pattern, determinism, fixed arrays, `finished` semantics).

## Security & safety
- Only write under `ctx->data_dir`; read assets from `ctx->assets_dir`; validate any file you parse.

## PR/commit checklist
- [ ] New rule has a unit test; `GAME.md` pseudocode, flowchart and concept table still match the code
- [ ] `bash tools/format.sh`, `bash tools/check_repo.sh` and the game's tests are clean

## Examples
- Good: `sandbox_paint(&s->world, cx, cy, s->brush, s->element2);` (engine call from `sbx_step`; the right button's element)
- Bad: a `sbx_State` local variable (400 KB on the stack) or a new element rule written in this folder instead of `core/`

## When stuck
Read `GAME.md` (Implementation steps), copy a pattern from the nearest Golden Sample in the root `AGENTS.md`, run the monkey test to find crashes.
