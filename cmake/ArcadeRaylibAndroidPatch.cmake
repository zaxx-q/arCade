# Patches the fetched raylib so its Android platform asks EGL for an OpenGL ES 3 context.
#
# raylib 6.2 builds for "ES 3.0" (OPENGL_VERSION), picks an ES 3 framebuffer config for it, and then creates the
# context with EGL_CONTEXT_CLIENT_VERSION hard-coded to 2. Some drivers hand out a 3.x context for that anyway,
# some do not, and the Synthwave City GPU renderer needs a real ES 3.0 one. The one line becomes "3 when raylib
# was built for ES 3.0, else 2".
#
# Run from cmake/ArcadeRaylib.cmake right after raylib is fetched:  cmake -DRAYLIB_SRC=<dir> -P this-file
# Safe to run again (it does nothing once patched). If upstream changed the line it stops with an error rather
# than building something that quietly asks for the wrong context: update the two strings below.
if(NOT RAYLIB_SRC)
  message(FATAL_ERROR "ArcadeRaylibAndroidPatch: pass -DRAYLIB_SRC=<raylib source dir>")
endif()
set(_file "${RAYLIB_SRC}/src/platforms/rcore_android.c")
set(_old "EGL_CONTEXT_CLIENT_VERSION, 2,")
set(_new "EGL_CONTEXT_CLIENT_VERSION, (rlGetVersion() == RL_OPENGL_ES_30)? 3 : 2, // arCade patch")

file(READ "${_file}" _text)
string(FIND "${_text}" "// arCade patch" _done)
if(NOT _done EQUAL -1)
  return()
endif()
string(FIND "${_text}" "${_old}" _at)
if(_at EQUAL -1)
  message(FATAL_ERROR "ArcadeRaylibAndroidPatch: '${_old}' is not in ${_file}. raylib changed: "
                      "check how its Android platform creates the EGL context and update cmake/ArcadeRaylibAndroidPatch.cmake")
endif()
string(REPLACE "${_old}" "${_new}" _text "${_text}")
file(WRITE "${_file}" "${_text}")
message(STATUS "raylib: the Android EGL context is now OpenGL ES 3 (cmake/ArcadeRaylibAndroidPatch.cmake)")
