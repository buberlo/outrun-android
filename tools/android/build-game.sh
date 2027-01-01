#!/bin/bash
# OutRun for Android (libmain.so), after build-sdk.sh, build-dxc.sh and the code generation (docs/ANDROID.md).
# Leaves the APK's libraries and the program's own files in $OUTRUN_ROOT/apk.
set -e
. "$(dirname "$0")/env.sh"
need_ndk
cd "$GAME"
B=out/build/android-arm64-release
# android_compat.h: the pieces of C++20 the NDK's library lacks (patches/sdk-android.patch).
extra=()
if [[ -n "$OUTRUN_NCNN_SOURCE" ]]; then extra+=("-DOUTRUN_NCNN_SOURCE=$OUTRUN_NCNN_SOURCE"); fi
if [[ "$OUTRUN_RG_ROTATE" == ON ]]; then extra+=("-DOUTRUN_ROTATE_PGO=${OUTRUN_ROTATE_PGO:-}"); fi
cmake -S . -B $B "${extra[@]}" "${NDK_CMAKE[@]}" "-DCMAKE_C_FLAGS=$ARM64_FLAGS $GAME_FLAGS" \
  "-DCMAKE_CXX_FLAGS=$ARM64_FLAGS $GAME_FLAGS -include $ROOT/sdk-android/include/rex/android_compat.h -D_LIBCPP_ENABLE_EXPERIMENTAL" \
  -DCMAKE_FIND_ROOT_PATH="$ROOT/sdk-android" -DOUTRUN_SDK_PREFIX="$ROOT/sdk-android" \
  -DOUTRUN_DXC_LIB="$ROOT/dxc-android/lib/libdxcompiler.so" -DBUILD_TESTING=OFF -DOUTRUN_NATIVE_RENDERER=ON -DOUTRUN_RG_ROTATE="${OUTRUN_RG_ROTATE:-OFF}"
cmake --build $B --parallel ${JOBS:-5} --target outrun
mkdir -p "$STAGE"
"$LLVM/bin/llvm-strip" --strip-debug -o "$STAGE/libmain.so" $B/libmain.so
for f in "$ROOT"/sdk-android/lib/{librexgpu-xenos,librexruntime,libTracyClient}.so "$ROOT/dxc-android/lib/libdxcompiler.so"; do
  "$LLVM/bin/llvm-strip" --strip-unneeded -o "$STAGE/$(basename "$f")" "$f"
done
cp "$LLVM/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$STAGE/"
# The program's own files, which install.sh copies beside the player's assets.
rm -rf "$ROOT/apk/files"
mkdir -p "$ROOT/apk/files"
cp -r native/hud native/native_pipelines.bin "$ROOT/apk/files/"
cp packaging/outrun.toml "$ROOT/apk/files/defaults.toml"
if [[ "$OUTRUN_RG_ROTATE" == ON ]]; then
  python3 tools/rotate/config.py packaging/outrun.toml > "$ROOT/apk/files/outrun.toml"
else
  cat packaging/outrun.toml tools/linux-arm64/phone.toml > "$ROOT/apk/files/outrun.toml"
fi
echo "== GAME-ANDROID-DONE $(date)"
