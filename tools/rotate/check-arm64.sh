#!/bin/bash
# Run game-independent CPU and mock Vulkan tests with the APK's NDK and CPU flags.
set -eo pipefail
umask 077
source "$(dirname "$0")/environment.sh"
source "$GAME/tools/android/env.sh"
need_ndk
cd "$GAME"
serial=${1:?Pass the RG Rotate adb serial explicitly}
rotate_adb() { adb -s "$serial" "$@"; }
[[ "$(rotate_adb shell getprop ro.product.model | tr -d '\r')" == 'RG Rotate' ]] ||
  { echo 'Expected an RG Rotate' >&2; exit 1; }
tests=(guest_math constant_cache vertex_layout shared_constants pacer shader_units used_units pipeline_cache vulkan_bindings)
runtime=
if [[ ${2:-} == --runtime ]]; then
  # Use only the shared libraries from the installed APK. The probe never
  # loads libmain or reads the game's data directory.
  apk=$(rotate_adb shell -T pm path outrun.recomp | sed -n 's/^package://p' | head -1)
  [[ "$apk" =~ ^/data/app/[a-zA-Z0-9./_=+~-]+/base\.apk$ ]] || {
    echo "Expected the locally built Rotate APK on this device." >&2; exit 1;
  }
  runtime="${apk%/*}/lib/arm64"
  tests+=(runtime_wait)
fi
mkdir -p private
work=$(mktemp -d "$GAME/private/rotate-check.XXXXXXXX")
device_dir=
cleanup() {
  if [[ -n "$device_dir" ]]; then
    rotate_adb shell "cd '$device_dir' && (test ! -e check || rm check) && cd .. && rmdir '$device_dir'" || true
  fi
  for name in "${tests[@]}"; do
    if [[ -f "$work/$name" ]]; then rm "$work/$name"; fi
  done
  rmdir "$work"
}
trap cleanup EXIT
headers=out/dependencies/plume/contrib
read -r -a flags <<<"$ARM64_FLAGS"
for name in "${tests[@]}"; do
  if [[ "$name" == runtime_wait ]]; then
    "$LLVM/bin/aarch64-linux-android${API}-clang++" -std=c++23 -O2 "${flags[@]}" \
      -I"$ROOT/sdk-android/include" -include rex/android_compat.h \
      tests/rotate/runtime_wait.cpp -L"$STAGE" -lrexruntime -o "$work/$name"
    continue
  fi
  "$LLVM/bin/aarch64-linux-android${API}-clang++" -std=c++23 -O3 "${flags[@]}" -static-libstdc++ \
    -Isrc -I"$headers/volk" -I"$headers/Vulkan-Headers/include" -Wl,-s \
    "tests/rotate/$name.cpp" -o "$work/$name"
done
path=$(rotate_adb shell -T 'mktemp -d /data/local/tmp/outrun-check.XXXXXXXX')
[[ "$path" =~ ^/data/local/tmp/outrun-check\.[a-zA-Z0-9]+$ ]]
device_dir=$path
for name in "${tests[@]}"; do
  rotate_adb push "$work/$name" "$device_dir/check" >/dev/null
  rotate_adb shell -T "cd '$device_dir' && chmod 700 check && TMPDIR='$device_dir' LD_LIBRARY_PATH='$runtime' ./check && rm check"
  echo "$name passed on ARM64"
done
