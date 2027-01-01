# Source from bash. OUTRUN_ROOT must be on a volume with symlinks and sufficient free space.
export GAME="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
export OUTRUN_ROOT="${OUTRUN_ROOT:-/Volumes/OutRunBuild}"
if [[ ! -d "$OUTRUN_ROOT" || "$OUTRUN_ROOT" == *" "* || "$OUTRUN_ROOT" == / || "$OUTRUN_ROOT" == "$GAME" ]]; then
  echo 'Set OUTRUN_ROOT to a separate mounted build directory without spaces.' >&2; return 1
fi
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export ANDROID_NDK="${ANDROID_NDK:-$ANDROID_HOME/ndk/29.0.14206865}"
export JAVA_HOME="${JAVA_HOME:-/opt/homebrew/opt/openjdk@17/libexec/openjdk.jdk/Contents/Home}"
export PATH="$JAVA_HOME/bin:$ANDROID_HOME/platform-tools:$ANDROID_HOME/build-tools/35.0.0:$PATH"
export HOST_CC="${HOST_CC:-/usr/bin/clang}" HOST_CXX="${HOST_CXX:-/usr/bin/clang++}"
export ARM64_FLAGS="${ARM64_FLAGS:--march=armv8.2-a+crypto+fp16+dotprod -mtune=cortex-a75}"
export JOBS="${JOBS:-5}"
export TMPDIR="$OUTRUN_ROOT/tmp"
export CLANG_MODULE_CACHE_PATH="$OUTRUN_ROOT/clang-cache"
mkdir -p "$OUTRUN_ROOT"/{logs,tmp,host,android,src}
export OUTRUN_RG_ROTATE=ON
export OUTRUN_NCNN_SOURCE="$OUTRUN_ROOT/src/ncnn"
export GAME_FLAGS="${GAME_FLAGS:--g0}"
