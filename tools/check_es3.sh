#!/usr/bin/env bash
# Runs the Synthwave City GPU renderer on OpenGL ES 3.0, the API an Android phone gives raylib, without a phone:
# arCade is built against raylib's "ES 3.0" backend and run on the desktop through Mesa (software EGL, under a
# virtual display when there is none). Every shader program is compiled by a real ES 3.0 driver, the render
# targets are created, and a frame is drawn; any "SWC:" warning (a shader that did not build, a target that is not
# complete, a fallback to the CPU renderer) fails the check. It does NOT prove the phone's own driver agrees:
# that is the one thing only a phone can test (docs/ANDROID.md).
#
#   bash tools/check_es3.sh [build-dir]        needs: cmake, a C compiler, libgles-dev, libegl-dev, xvfb (+ the X11
#                                              development packages of the normal Linux build)
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
build="${1:-build/es3}"
out="$build/smoke-out"
log="$build/es3-smoke.log"

fail() { echo "FAIL: $*"; exit 1; }

cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DOPENGL_VERSION="ES 3.0" -DARCADE_ONLINE=OFF \
  -DARCADE_BUILD_TESTS=OFF >/dev/null || fail "cmake configure"
grep -q '^OPENGL_VERSION:STRING=ES 3.0$' "$build/CMakeCache.txt" || fail "raylib was not configured for OpenGL ES 3.0"
cmake --build "$build" --target arCade -j "$(nproc 2>/dev/null || echo 2)" >/dev/null || fail "build"

run=()
if [ -z "${DISPLAY:-}" ]; then
  command -v xvfb-run >/dev/null || fail "no display and no xvfb-run (apt-get install xvfb)"
  run=(xvfb-run -a)
fi
rm -rf "$out"
mkdir -p "$out"
# the same smoke run as the CPU/GL 3.3 builds, in the game that owns the GPU renderer, on a phone's quality tier
LIBGL_ALWAYS_SOFTWARE=1 ARCADE_TOUCH_UI=1 "${run[@]}" "$build/bin/arCade" --smoke synthwave_city --frames 120 \
  --out "$out" >"$log" 2>&1
rc=$?
cat "$log"
[ "$rc" -eq 0 ] || fail "the smoke run exited with $rc"
if grep -q 'SWC:' "$log"; then fail "the GPU renderer warned (see the SWC: lines above)"; fi
[ -s "$out/synthwave_city.png" ] || fail "no screenshot was written"
echo "OK: Synthwave City ran on OpenGL ES 3.0 without a warning"
