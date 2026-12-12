# The hub executable. Every game found in games/ and deferred/ is linked in through the generated registry.
# backdrop.c draws the Synthwave City game behind the menu (through synthwave_city_session.h, which reaches the
# hub because every game library exports its own folder as an include directory), so that game must exist.
# It sits in games/ with the others (a copy parked in deferred/ would work too: the folder only decides whether
# the menu lists it).
if(NOT "synthwave_city" IN_LIST ARCADE_REGISTERED_IDS)
  message(FATAL_ERROR "app/backdrop.c needs the game 'synthwave_city' (games/ or deferred/): it is the hub's backdrop")
endif()

set(ARCADE_APP_SOURCES main.c screens.c backdrop.c smoke.c online.c "${ARCADE_REGISTRY_SOURCE}")
if(ANDROID)
  # Android starts a NativeActivity, which loads a shared library and calls into it: the hub is libarcade.so
  # (android.app.lib_name = "arcade" in android/AndroidManifest.xml) and its main() is called by raylib's
  # android_main(). tools/build_apk.sh packs the library into the .apk.
  add_library(arCade SHARED ${ARCADE_APP_SOURCES})
  set_target_properties(arCade PROPERTIES OUTPUT_NAME arcade LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
  # ANativeActivity_onCreate is the entry point Android looks for. It lives in native_app_glue, which raylib
  # compiled into libraylib.a: a linker takes an object out of a static library only when something needs it,
  # and nothing in our code does, so it is asked for by name (this is what raylib's own examples do).
  # The page size flags make every segment 16 KB aligned, which Android 15+ devices with 16 KB pages require
  # (NDK r28 does this by itself; the flags keep an older NDK correct). Release builds are stripped.
  target_link_options(arCade PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384
                      -Wl,-z,common-page-size=16384 $<$<CONFIG:Release>:-Wl,--strip-all>)
else()
  add_executable(arCade ${ARCADE_APP_SOURCES})
endif()
target_link_libraries(arCade PRIVATE arcade_gfx)
foreach(_id IN LISTS ARCADE_REGISTERED_IDS)
  target_link_libraries(arCade PRIVATE game_${_id})
endforeach()
arcade_apply_warnings(arCade)

# ---- Online leaderboard ----
# libcurl is the one network dependency, and an optional one: AUTO uses it when it is installed and builds
# without it otherwise (the Online tab then says so), ON makes it required, OFF never looks for it.
# ARCADE_ONLINE_BUNDLE_CURL (what releases use) builds libcurl from source and links it statically instead of
# using the system's, so that the program needs no libcurl when it runs (cmake/ArcadeCurl.cmake). OFF wins.
set(ARCADE_ONLINE "AUTO" CACHE STRING "Online leaderboard: AUTO (use libcurl when found), ON (require it) or OFF")
set_property(CACHE ARCADE_ONLINE PROPERTY STRINGS AUTO ON OFF)
option(ARCADE_ONLINE_BUNDLE_CURL "Online leaderboard: build libcurl from source and link it statically (releases)" OFF)
set(ARCADE_ONLINE_URL "https://arcade-leaderboard.zaxx-q.workers.dev" CACHE STRING
    "Server of the online leaderboard (https://host; the ARCADE_ONLINE_URL environment variable overrides it)")

# Online on Android: the NDK has no libcurl and no TLS library, so libcurl is always the bundled one there, with
# mbedTLS built from source (cmake/ArcadeCurl.cmake). The phone's own certificate folder is not readable by an
# app, so the trusted certificates ship inside the program (assets/certs/cacert.pem) and net_curl.c hands them to
# libcurl (ARCADE_CURL_EMBEDDED_CA). The manifest asks for android.permission.INTERNET, the only permission.
# docs/ANDROID.md has the details.
if(ANDROID AND NOT ARCADE_ONLINE STREQUAL "OFF")
  set(ARCADE_ONLINE_BUNDLE_CURL ON)
endif()

set(ARCADE_CURL_DEFS "") # compile definitions of every target that builds net_curl.c (empty = no libcurl)
set(ARCADE_CURL_DESC "")
if(NOT ARCADE_ONLINE STREQUAL "OFF")
  if(ARCADE_ONLINE_BUNDLE_CURL)
    include(ArcadeCurl) # stops with an error when it cannot: a release must never silently lose the Online tab
    set(ARCADE_CURL_DESC "libcurl ${ARCADE_CURL_VERSION}, built in (static, TLS: ${ARCADE_CURL_TLS_USED})")
    set(ARCADE_CURL_DEFS ARCADE_HAVE_CURL=1)
    if(ARCADE_CURL_TLS_USED STREQUAL "mbedtls")
      # no certificate store of its own, and none to count on (Android): the list ships inside the program
      list(APPEND ARCADE_CURL_DEFS ARCADE_CURL_EMBEDDED_CA=1)
    elseif(NOT ARCADE_CURL_TLS_USED STREQUAL "schannel")
      # no certificate store of its own there: net_curl.c looks for the system's file when it runs
      list(APPEND ARCADE_CURL_DEFS ARCADE_CURL_NEEDS_CA_BUNDLE=1)
    endif()
  else()
    if(ARCADE_ONLINE STREQUAL "ON")
      find_package(CURL REQUIRED)
    else()
      find_package(CURL QUIET)
    endif()
    if(CURL_FOUND)
      set(ARCADE_CURL_DESC "libcurl ${CURL_VERSION_STRING}")
      set(ARCADE_CURL_DEFS ARCADE_HAVE_CURL=1)
    endif()
  endif()
endif()

if(ARCADE_CURL_DEFS)
  target_sources(arCade PRIVATE net_curl.c)
  target_link_libraries(arCade PRIVATE CURL::libcurl)
  target_compile_definitions(arCade PRIVATE ${ARCADE_CURL_DEFS})
  message(STATUS "Online leaderboard: ${ARCADE_CURL_DESC}, server ${ARCADE_ONLINE_URL}")
  if(NOT ANDROID) # programs that run on this computer: not for a phone's build
    # Developer tool: runs the real client code against a real server (not part of ctest: it needs a network).
    add_executable(arcade_online_probe online_probe.c net_curl.c)
    target_link_libraries(arcade_online_probe PRIVATE arcade_core CURL::libcurl)
    target_compile_definitions(arcade_online_probe PRIVATE ${ARCADE_CURL_DEFS})
    arcade_apply_warnings(arcade_online_probe)
    # The player's side of it (opt-in, what is remembered and forgotten), tested without a network.
    add_executable(test_online ../tests/test_online.c online.c net_curl.c)
    target_include_directories(test_online PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(test_online PRIVATE ${ARCADE_CURL_DEFS} ARCADE_ONLINE_DEFAULT_URL="http://127.0.0.1:9")
    target_link_libraries(test_online PRIVATE arcade_core CURL::libcurl)
    arcade_apply_warnings(test_online)
    add_test(NAME app.online COMMAND test_online)
  endif()
elseif(ARCADE_ONLINE STREQUAL "OFF")
  message(STATUS "Online leaderboard: off (ARCADE_ONLINE=OFF)")
else()
  message(STATUS "Online leaderboard: off (libcurl not found; install its development files, or pass -DARCADE_ONLINE=OFF)")
endif()
target_compile_definitions(arCade PRIVATE ARCADE_ONLINE_DEFAULT_URL="${ARCADE_ONLINE_URL}")

# Nothing else to ship: assets/ is compiled into the executable (cmake/ArcadeAssets.cmake), so build/<preset>/bin/arCade
# is the same single file that a release contains.
