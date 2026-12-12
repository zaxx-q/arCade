# arcade_core: pure C (no raylib). Everything in here is unit-testable on any machine.
# assets/ is compiled into this library (see cmake/ArcadeAssets.cmake): the executable needs no files next to it.
arcade_embed_assets(ARCADE_ASSETS_C)
add_library(arcade_core STATIC
  src/rng.c src/str.c src/state.c src/input.c src/leaderboard.c src/lbnet.c src/sortlib.c src/sandbox.c src/sandbox_elements.c src/sandbox_move.c src/sandbox_react.c src/sandbox_heat.c src/sandbox_burst.c src/sandbox_color.c
  src/vault.c src/fx.c src/cli.c src/view.c src/touch.c src/listdrag.c src/hubfly.c src/accel.c src/osk.c src/synth.c src/midi.c src/assets.c "${ARCADE_ASSETS_C}")
target_include_directories(arcade_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_BINARY_DIR}/generated") # generated arcade/version.h
if(NOT MSVC)
  target_link_libraries(arcade_core PUBLIC m)
endif()
arcade_apply_warnings(arcade_core)

# arcade_gfx: raylib front-end helpers (window, frame loop, input polling, drawing, hub UI).
if(NOT ARCADE_LOGIC_ONLY)
  add_library(arcade_gfx STATIC gfx/gfx.c gfx/gfx_draw.c gfx/gfx_text.c gfx/gfx_touch.c gfx/gfx_accel.c)
  target_include_directories(arcade_gfx PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(arcade_gfx PUBLIC arcade_core raylib)
  if(ARCADE_HEADLESS)
    target_compile_definitions(arcade_gfx PUBLIC ARCADE_HEADLESS_BUILD=1)
  endif()
  if(ANDROID) # the NDK toolchain file sets ANDROID: the touch screen is the real input there
    target_compile_definitions(arcade_gfx PUBLIC ARCADE_ANDROID=1)
    target_sources(arcade_gfx PRIVATE gfx/gfx_android.c)
    target_include_directories(arcade_gfx PRIVATE "${ARCADE_ANDROID_GLUE_DIR}") # android_native_app_glue.h
    target_link_libraries(arcade_gfx PRIVATE android) # the sensor and looper API (raylib links it too)
  endif()
  arcade_apply_warnings(arcade_gfx)
endif()
