#!/bin/bash
set -eo pipefail
source "$(dirname "$0")/environment.sh"
cd "$GAME"
sdk="$OUTRUN_ROOT/rexglue-sdk"
host="$OUTRUN_ROOT/rexglue-host"
if [[ ! -e out ]]; then
  mkdir -p "$OUTRUN_ROOT/game-out"
  ln -s "$OUTRUN_ROOT/game-out" out
fi
mkdir -p out/dependencies
patch_series() {
  local where="$1" p
  shift
  for p in "$@"; do
    if git -C "$where" apply --reverse --check "$GAME/patches/$p.patch" 2>/dev/null; then continue; fi
    echo "Applying $p to $where"
    git -C "$where" apply --whitespace=nowarn "$GAME/patches/$p.patch"
  done
}
case "$1" in
  prepare)
    test "$(git -C "$sdk" rev-parse HEAD)" = 3eb9b511b4140d2769e27be63eae57d41bfa2afa
    test -f "$sdk/thirdparty/FFmpeg/libavcodec/wmaprodec.c"
    if [[ ! -f "$sdk/.rotate-base" ]]; then
      python3 tools/Apply-SdkPatches.py "$sdk"
      touch "$sdk/.rotate-base"
    fi
    if [[ ! -f "$sdk/.rotate-linux" ]]; then
      patch_series "$sdk" sdk-linux xma-start-latency sdk-deck-freeze sdk-thread-start sdk-timer-queue-linux sdk-procmap-query
      touch "$sdk/.rotate-linux"
    fi
    if [[ ! -d "$host" ]]; then
      # Keep the host and Android runtime sources independent, sharing only pinned dependencies.
      mkdir "$host.stage"
      git -C "$sdk" ls-files -z | while IFS= read -r -d '' f; do
        if [[ ! -d "$sdk/$f" ]]; then printf '%s\0' "$f"; fi
      done | tar -C "$sdk" -cf - --null -T - | tar -C "$host.stage" -xf -
      git -C "$sdk" ls-files --others --exclude-standard -z | tar -C "$sdk" -cf - --null -T - | tar -C "$host.stage" -xf -
      git -C "$sdk" config --file .gitmodules --get-regexp '\.path$' | while read -r key dir; do
        ln -s "$sdk/$dir" "$host.stage/$dir"
      done
      mv "$host.stage" "$host"
    fi
    if [[ ! -f "$host/.rotate-host" ]]; then
      patch_series "$host" sdk-macos sdk-arm64-barriers
      touch "$host/.rotate-host"
    fi
    if [[ ! -f "$sdk/.rotate-android" ]]; then
      patch_series "$sdk" sdk-old-kernel sdk-commit-without-maps sdk-arm64-barriers sdk-android stereo-downmix
      touch "$sdk/.rotate-android"
    fi
    patch_series "$sdk" sdk-rotate sdk-rotate-timing sdk-rotate-paint sdk-rotate-native sdk-rotate-wait
    ;;

  renderer)
    for dep in plume XenosRecomp; do
      test -e "out/dependencies/$dep" || ln -s "$OUTRUN_ROOT/src/$dep" "out/dependencies/$dep"
    done
    patch_series "$OUTRUN_ROOT/src/plume" plume plume-android plume-rotate plume-rotate-ubo plume-rotate-state plume-rotate-cache
    patch_series "$OUTRUN_ROOT/src/XenosRecomp" xenosrecomp
    ;;
  host)
    llvm="${HOST_LLVM:-/opt/homebrew/opt/llvm}"
    cmake -S "$host" -B "$OUTRUN_ROOT/host/sdk" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER="$llvm/bin/clang" -DCMAKE_CXX_COMPILER="$llvm/bin/clang++" \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=26.0 -DCMAKE_EXPORT_NO_PACKAGE_REGISTRY=ON \
      -DREXGLUE_USE_VULKAN=ON -DREXGLUE_OUTRUN_SPATIAL_FILTERS=ON -DREXGLUE_BUILD_TESTS=OFF
    cmake --build "$OUTRUN_ROOT/host/sdk" -j "$JOBS" --target rexglue ;;
  android) bash tools/android/build-sdk.sh ;;
  dxc)
    # DXC v1.8.2407 still uses CMP0051 OLD, removed from CMake 4.
    if [[ -x "$ANDROID_HOME/cmake/3.22.1/bin/cmake" ]]; then
      export PATH="$ANDROID_HOME/cmake/3.22.1/bin:$PATH"
    fi
    patch_series "$OUTRUN_ROOT/dxc" dxc-libcxx
    bash tools/android/build-dxc.sh ;;
  *) echo "Usage: $0 prepare|renderer|host|android|dxc" >&2; exit 2 ;;
esac
