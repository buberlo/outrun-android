#!/bin/bash
# Host plus cross-build. Stages are independently restartable.
set -eo pipefail
umask 077
source "$(dirname "$0")/environment.sh"
cd "$GAME"
case "$1" in
  generate)
    bash tools/rotate/import.sh
    "$OUTRUN_ROOT/rexglue-host/out/mac-arm64/rexglue" codegen outrun_manifest.toml
    test -s generated/default/outrun_init.h
    test -s generated/default/sources.cmake
    grep -q '__atomic_thread_fence' generated/default/outrun_recomp.*.cpp || {
      echo "ARM64 memory barriers missing from generated sources." >&2; exit 1;
    }
    ;;
  apk)
    test -s generated/default/outrun_init.h
    test -s "$OUTRUN_ROOT/dxc-android/lib/libdxcompiler.so"
    test -s "$OUTRUN_ROOT/sdk-android/lib/cmake/rexglue/rexglueConfig.cmake"
    if [[ ! -e "$OUTRUN_ROOT/apk" && ! -L "$OUTRUN_ROOT/apk" ]]; then
      mkdir -p private/android
      ln -s "$GAME/private/android" "$OUTRUN_ROOT/apk"
    fi
    bash tools/android/build-game.sh
    bash tools/android/make-apk.sh
    apksigner verify "$OUTRUN_ROOT/apk/outrun.apk"
    ;;
  all)
    bash tools/rotate/import.sh "$2"
    bash tools/rotate/fetch.sh
    for stage in prepare renderer host; do bash tools/rotate/sdk.sh "$stage"; done
    bash "$0" generate
    for stage in dxc android; do bash tools/rotate/sdk.sh "$stage"; done
    bash "$0" apk
    ;;
  *) echo "Usage: $0 all [STFS file] | generate | apk" >&2; exit 2 ;;
esac
