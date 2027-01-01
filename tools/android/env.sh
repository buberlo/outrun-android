# Sourced by the scripts here. OUTRUN_ROOT holds rexglue-sdk, game and dxc (as in docs/LINUX.md).
ROOT=${OUTRUN_ROOT:-$HOME/outrun}
GAME=${GAME:-$ROOT/game}
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# The phone's CPU. These need a Cortex-A55/A75 or newer (2018 on); -march=armv8-a+crypto for older ones.
ARM64_FLAGS=${ARM64_FLAGS:-"-march=armv8.2-a+crypto+fp16+dotprod -mtune=cortex-a76"}
API=30  # Android 11, the oldest version the APK installs on
STAGE=$ROOT/apk/lib/arm64-v8a  # the libraries make-apk.sh packs
case "$(uname -s)" in
  Darwin) NDK_HOST=darwin-x86_64 ;;
  Linux) NDK_HOST=linux-x86_64 ;;
  *) echo "Unsupported Android build host" >&2; exit 1 ;;
esac
LLVM=${ANDROID_NDK:-}/toolchains/llvm/prebuilt/$NDK_HOST
need_ndk() {
  [ -x "$LLVM/bin/clang" ] || { echo "Set ANDROID_NDK to an NDK for $NDK_HOST"; exit 1; }
  NDK_CMAKE=(-G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake"
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-$API -DANDROID_STL=c++_shared)
}
