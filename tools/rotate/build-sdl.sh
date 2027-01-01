#!/bin/bash
set -eo pipefail
source "$(dirname "$0")/environment.sh"
source "$GAME/tools/android/env.sh"
need_ndk
cmake -S "$ROOT/rexglue-sdk/thirdparty/sdl3" -B "$ROOT/android/probe-sdl" "${NDK_CMAKE[@]}" \
 -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_VULKAN=ON
cmake --build "$ROOT/android/probe-sdl" --target SDL3-shared -j "${JOBS:-5}"
