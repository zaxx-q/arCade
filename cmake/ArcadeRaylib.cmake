# Fetches and builds raylib. Pinned by tag; override the tag with -DARCADE_RAYLIB_TAG=...
# Offline / local copy:  -DFETCHCONTENT_SOURCE_DIR_RAYLIB=/path/to/raylib
include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
if(ARCADE_HEADLESS)
  # raylib >= 6.0: CPU software renderer rendering into a memory framebuffer. No window, no GPU.
  set(PLATFORM "Memory" CACHE STRING "" FORCE)
elseif(ANDROID)
  # raylib's own Android platform (NativeActivity + OpenGL ES). It reads ANDROID_NDK to compile the NDK's
  # native_app_glue into libraylib.a, so the variable must be known here.
  # ANDROID_NDK and ARCADE_ANDROID_GLUE_DIR are resolved early in the root CMakeLists.txt (core needs it).
  if(NOT EXISTS "${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c")
    message(FATAL_ERROR "Android build: the NDK was not found (ANDROID_NDK='${ANDROID_NDK}'). Set ANDROID_NDK_HOME to an NDK r28 or newer, see docs/ANDROID.md")
  endif()
  set(PLATFORM "Android" CACHE STRING "" FORCE)
  # OpenGL ES 3.0, not raylib's default ES 2.0: the Synthwave City GPU renderer (HDR targets, MSAA, instancing,
  # bloom) needs it, and every arm64 phone has it. Needs the two changes after FetchContent_MakeAvailable below.
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
else()
  set(PLATFORM "Desktop" CACHE STRING "" FORCE)
endif()

FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG        ${ARCADE_RAYLIB_TAG}
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(raylib)

if(ANDROID AND NOT ARCADE_HEADLESS)
  # 1. raylib creates its EGL context as version 2 (see the patch file); ask for 3.
  execute_process(COMMAND "${CMAKE_COMMAND}" "-DRAYLIB_SRC=${raylib_SOURCE_DIR}" -P "${CMAKE_CURRENT_LIST_DIR}/ArcadeRaylibAndroidPatch.cmake"
                  RESULT_VARIABLE _patch_rc)
  if(NOT _patch_rc EQUAL 0)
    message(FATAL_ERROR "patching raylib for an OpenGL ES 3 context failed (see above)")
  endif()
  # 2. The NDK's libGLESv2.so only declares the ES 2.0 functions; the ES 3.0 ones (VAOs, instancing, MSAA
  #    renderbuffers, blit...) are in libGLESv3.so, which every device since Android 4.3 has.
  target_link_libraries(raylib PRIVATE GLESv3)
endif()
