# Builds libcurl from source and links it STATICALLY. Used by release builds (-DARCADE_ONLINE_BUNDLE_CURL=ON).
#
# Why: a release must run on a computer that has nothing installed but the desktop libraries. A system libcurl
# would be a run-time dependency (libcurl.so.4 on Linux, libcurl-4.dll on Windows): without it the game would
# not start at all. Built in, it is just part of the executable.
#
# What is built: the library only, HTTP(S) only, nothing optional (no zlib, brotli, zstd, HTTP/2, IDN, PSL, SSH).
#   Windows: TLS by Schannel, the TLS library of Windows. No OpenSSL, and the certificates come from the Windows
#            certificate store.
#   Android: TLS by mbedTLS, built from source here (CMake only: no perl, no system package, and the NDK ships no
#            TLS library). A phone keeps its trusted certificates where an app may not read them, so the list ships
#            inside the app (assets/certs/cacert.pem, tools/update_ca_bundle.sh) and app/net_curl.c gives it to
#            libcurl (ARCADE_CURL_EMBEDDED_CA, set by app/CMakeLists.txt).
#   Others:  TLS by OpenSSL, linked statically (needs libssl.a and libcrypto.a: Debian/Ubuntu `libssl-dev`,
#            Fedora `openssl-devel openssl-static`). No CA bundle path is built in (the build computer's path would
#            be wrong on other distributions): app/net_curl.c looks for one when the program runs
#            (ARCADE_CURL_NEEDS_CA_BUNDLE, set by app/CMakeLists.txt).
#
# ARCADE_CURL_TLS (AUTO, OPENSSL, SCHANNEL or MBEDTLS) picks the library; AUTO is what the lines above say.
# MBEDTLS also works on Linux, which is how the Android path is tried without a phone (tools/tests/test_online_tls.sh).
#
# Result: the target CURL::libcurl, and ARCADE_CURL_VERSION. A bundled build that cannot be made stops the
# configure step with an error: it never turns into a build without the Online tab.
#
# Pinned by URL + SHA-256 (the way raylib is pinned by tag). To update: change ARCADE_CURL_VERSION and
# ARCADE_CURL_SHA256 together (sha256sum of the .tar.xz from https://github.com/curl/curl/releases) and re-read
# the options below against that release's CMakeLists.txt. The same for mbedTLS (ARCADE_MBEDTLS_VERSION and
# ARCADE_MBEDTLS_SHA256, the .tar.bz2 from https://github.com/Mbed-TLS/mbedtls/releases): stay on the 3.6 LTS line.
# Offline / local copy:  -DFETCHCONTENT_SOURCE_DIR_CURL=/path/to/curl-<version>
#                        -DFETCHCONTENT_SOURCE_DIR_MBEDTLS=/path/to/mbedtls-<version>
include_guard(GLOBAL)
include(FetchContent)

set(ARCADE_CURL_VERSION "8.23.0")
set(ARCADE_CURL_SHA256 "8dadd7d2536a314f982ad05a651b713f426bf7d02cc2c76cffb9796f2218e6c5")
set(ARCADE_MBEDTLS_VERSION "3.6.8")
set(ARCADE_MBEDTLS_SHA256 "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b")

set(ARCADE_CURL_TLS "AUTO" CACHE STRING "TLS library of the bundled libcurl: AUTO (Schannel on Windows, mbedTLS on Android, else OpenSSL), OPENSSL, SCHANNEL or MBEDTLS")
set_property(CACHE ARCADE_CURL_TLS PROPERTY STRINGS AUTO OPENSSL SCHANNEL MBEDTLS)

# A function, so that the settings below stay out of the rest of the project (cache entries excepted).
function(arcade_bundle_curl)
  string(REPLACE "." "_" _tag "${ARCADE_CURL_VERSION}")
  set(_url "https://github.com/curl/curl/releases/download/curl-${_tag}/curl-${ARCADE_CURL_VERSION}.tar.xz")

  if(POLICY CMP0135) # the extracted files get the time of the download, not of the archive
    cmake_policy(SET CMP0135 NEW)
  endif()

  # libcurl is written for the compiler's own C dialect: the strict -std=c99 of arCade's code is not for it.
  unset(CMAKE_C_STANDARD)
  unset(CMAKE_C_STANDARD_REQUIRED)
  set(CMAKE_C_EXTENSIONS ON)

  # The library only: no curl tool, no tests, no examples, no manual pages, no install rules.
  set(_off BUILD_CURL_EXE BUILD_SHARED_LIBS BUILD_TESTING BUILD_EXAMPLES BUILD_LIBCURL_DOCS BUILD_MISC_DOCS
           ENABLE_CURL_MANUAL)
  foreach(_name IN LISTS _off)
    set(${_name} OFF CACHE BOOL "" FORCE)
  endforeach()
  set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
  set(CURL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)

  # HTTP and HTTPS only (net_curl.c allows nothing else, whatever a server answers with).
  foreach(_proto DICT FILE FTP GOPHER IMAP LDAP LDAPS MQTT POP3 RTSP SMTP TELNET TFTP)
    set(CURL_DISABLE_${_proto} ON CACHE BOOL "" FORCE)
  endforeach()

  # Nothing optional: every one of these is a library that would have to be found, built and shipped as well.
  foreach(_name CURL_ZLIB CURL_BROTLI CURL_ZSTD)
    set(${_name} OFF CACHE STRING "" FORCE)
  endforeach()
  set(_off USE_NGHTTP2 USE_LIBIDN2 CURL_USE_LIBPSL CURL_USE_LIBSSH2 CURL_USE_LIBSSH ENABLE_ARES)
  foreach(_name IN LISTS _off)
    set(${_name} OFF CACHE BOOL "" FORCE)
  endforeach()

  # TLS.
  string(TOLOWER "${ARCADE_CURL_TLS}" _tls)
  if(_tls STREQUAL "auto")
    if(WIN32)
      set(_tls "schannel")
    elseif(ANDROID)
      set(_tls "mbedtls")
    else()
      set(_tls "openssl")
    endif()
  endif()
  if(_tls STREQUAL "schannel" AND NOT WIN32)
    message(FATAL_ERROR "ARCADE_CURL_TLS=SCHANNEL only exists on Windows.")
  endif()

  if(_tls STREQUAL "schannel")
    set(CURL_USE_SCHANNEL ON CACHE BOOL "" FORCE)
    set(CURL_USE_OPENSSL OFF CACHE BOOL "" FORCE)
    set(CURL_DISABLE_CA_SEARCH ON CACHE BOOL "" FORCE) # never trust a certificate file found in PATH
  elseif(_tls STREQUAL "mbedtls")
    # mbedTLS, built here from source and linked statically. Its own CMake needs no perl or python when the
    # generated files are not asked for (the release tarball carries them), and nothing but the library.
    FetchContent_Declare(mbedtls
      URL      https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${ARCADE_MBEDTLS_VERSION}/mbedtls-${ARCADE_MBEDTLS_VERSION}.tar.bz2
      URL_HASH SHA256=${ARCADE_MBEDTLS_SHA256})
    foreach(_name ENABLE_PROGRAMS ENABLE_TESTING MBEDTLS_FATAL_WARNINGS USE_SHARED_MBEDTLS_LIBRARY
                  INSTALL_MBEDTLS_HEADERS GEN_FILES)
      set(${_name} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(USE_STATIC_MBEDTLS_LIBRARY ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(mbedtls)
    # curl's FindMbedTLS.cmake reads these four; library targets work where it expects file paths.
    set(MBEDTLS_INCLUDE_DIR "${mbedtls_SOURCE_DIR}/include" CACHE PATH "" FORCE)
    set(MBEDTLS_LIBRARY mbedtls CACHE STRING "" FORCE)
    set(MBEDX509_LIBRARY mbedx509 CACHE STRING "" FORCE)
    set(MBEDCRYPTO_LIBRARY mbedcrypto CACHE STRING "" FORCE)
    set(CURL_USE_MBEDTLS ON CACHE BOOL "" FORCE)
    set(CURL_USE_OPENSSL OFF CACHE BOOL "" FORCE)
    set(CURL_CA_BUNDLE "none" CACHE STRING "" FORCE) # the trusted certificates are given to libcurl by net_curl.c
    set(CURL_CA_PATH "none" CACHE STRING "" FORCE)
  elseif(_tls STREQUAL "openssl")
    set(OPENSSL_USE_STATIC_LIBS ON) # read by find_package(OpenSSL), here and inside curl's own CMakeLists.txt
    find_package(OpenSSL QUIET)
    if(NOT OpenSSL_FOUND)
      message(FATAL_ERROR
        "ARCADE_ONLINE_BUNDLE_CURL needs the static OpenSSL libraries (libssl.a, libcrypto.a) and headers "
        "(Debian/Ubuntu: libssl-dev, Fedora: openssl-devel openssl-static).")
    endif()
    set(CURL_USE_OPENSSL ON CACHE BOOL "" FORCE)
    set(CURL_DISABLE_OPENSSL_AUTO_LOAD_CONFIG ON CACHE BOOL "" FORCE) # this computer's openssl.cnf is not ours
    set(CURL_CA_BUNDLE "none" CACHE STRING "" FORCE)
    set(CURL_CA_PATH "none" CACHE STRING "" FORCE)
  else()
    message(FATAL_ERROR "ARCADE_CURL_TLS='${ARCADE_CURL_TLS}': use AUTO, OPENSSL, SCHANNEL or MBEDTLS.")
  endif()
  set(ARCADE_CURL_TLS_USED "${_tls}" PARENT_SCOPE) # for app/CMakeLists.txt: which certificates net_curl.c must supply

  FetchContent_Declare(curl
    URL      ${_url}
    URL_HASH SHA256=${ARCADE_CURL_SHA256})
  FetchContent_MakeAvailable(curl)

  if(NOT TARGET CURL::libcurl)
    message(FATAL_ERROR "ArcadeCurl: libcurl ${ARCADE_CURL_VERSION} did not define the target CURL::libcurl.")
  endif()
endfunction()

arcade_bundle_curl()
