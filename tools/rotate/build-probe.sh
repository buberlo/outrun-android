#!/bin/bash
set -eo pipefail
source "$(dirname "$0")/environment.sh"
source "$GAME/tools/android/env.sh"
need_ndk
S="$ROOT/rexglue-sdk/thirdparty/sdl3"
D="$ROOT/android/probe-sdl"
W="$ROOT/android/probe"
P="$GAME/tests/rotate"
JAR="$ANDROID_HOME/platforms/android-35/android.jar"
[[ -f "$D/libSDL3.so" ]] || bash "$GAME/tools/rotate/build-sdl.sh"
mkdir -p "$W"/{classes,dex,lib/arm64-v8a}
cd "$W"
for type in vert frag; do
  "$ANDROID_NDK/shader-tools/$NDK_HOST/glslc" --target-env=vulkan1.1 "$P/pattern.$type" -o "$type.spv"
  "$ANDROID_NDK/shader-tools/$NDK_HOST/spirv-val" --target-env vulkan1.1 "$type.spv"
done
python3 - <<'PY'
import struct
with open('pattern.h','w') as f:
    for name in ('vert','frag'):
        data=open(name+'.spv','rb').read()
        words=','.join(hex(x[0]) for x in struct.iter_unpack('<I',data))
        print('static constexpr uint32_t '+name+'[] = {'+words+'};',file=f)
PY
"$LLVM/bin/aarch64-linux-android30-clang++" -std=c++20 -O2 -Wall -Werror -fPIC -shared -static-libstdc++ \
  -I"$GAME/src" -I"$S/include" -I. "$P/probe.cpp" -L"$D" -lSDL3 -lvulkan -llog -landroid -o lib/arm64-v8a/libmain.so
"$LLVM/bin/llvm-strip" --strip-unneeded -o lib/arm64-v8a/libSDL3.so "$D/libSDL3.so"
cp "$LLVM/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" lib/arm64-v8a/
find "$S/android-project/app/src/main/java" -name '*.java' -print0 | xargs -0 javac --release 11 -nowarn -cp "$JAR" -d classes "$P/Check.java"
d8 --release --min-api 30 --lib "$JAR" --output dex $(find classes -name '*.class')
aapt2 link -o check-base.apk -I "$JAR" --manifest "$P/AndroidManifest.xml"
cp dex/classes.dex .
zip -q check-base.apk classes.dex lib/arm64-v8a/*.so
zipalign -f 4 check-base.apk aligned.apk
if [[ ! -f probe.p12 ]]; then
  keytool -genkeypair -keystore probe.p12 -storetype PKCS12 -storepass android -alias probe -keyalg RSA -keysize 2048 -validity 3650 -dname "CN=Rotate diagnostic"
fi
apksigner sign --ks probe.p12 --ks-pass pass:android --out check.apk aligned.apk
apksigner verify check.apk
echo "Verified $W/check.apk"
