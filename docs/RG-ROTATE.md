# OutRun on the RG Rotate

This target builds the Android ARM64 fork at `5f64eae` (0.9.4) for Android 11 or later. It uses the device's Vulkan driver. Keep your package, generated C++, profiles, signing key, runtime files, and APK private.

## Local build on Apple Silicon

Use a separate, mounted build directory with symlink support, a path without spaces and adequate free space. This checkout uses `/Volumes/OutRunBuild`. On this Mac the build volume is a case-sensitive APFS sparse image on the USB HDD. Prefer a local SSD for builds. A fresh checkout needs Git, CMake 4, Ninja, Python 3.11+, Apple Clang, Homebrew LLVM, JDK 17, Android SDK 35, build-tools 35.0.0, NDK 29.0.14206865 and Android SDK CMake 3.22.1 for DXC. Paths are configurable in the environment. The APK targets ARM64 with API 30 as the minimum.

From the checkout, pass the path to your own XBLA base-game file, inside the title's 000D0000 folder. The importer refuses a mismatched executable and leaves the original package alone.

```bash
export OUTRUN_ROOT=/Volumes/OutRunBuild
bash tools/rotate/build.sh all "$HOME"/Downloads/58410968/000D0000/375*
```

The build pins and patches the SDK, Plume, XenosRecomp, DXC and ncnn. ReXGlue runs on the Mac and emits C++ under `generated/default`. The build verifies the guest memory fences. The NDK compiles the game, then the Android build tools sign and verify the APK. For source-only updates use `bash tools/rotate/build.sh apk`. For SDK patches, first run `bash tools/rotate/sdk.sh prepare` and `bash tools/rotate/sdk.sh android`. Keep the dependency trees separate from other ports.

The first build creates a local signing key at `~/.android/outrun-rotate-private.p12`. Retain that key to install future updates over the same package. This local build is debuggable for app-private ADB transfers. Do not distribute it.

## Install

Connect just the intended handheld or select it by its exact serial. This installer also checks the model. The first install streams the assets and verifies SHA-256 for each file before the game can use the folder. Subsequent installs use the same signature and keep local settings and saves. The APK alone does not include the assets.

```bash
adb devices -l
SERIAL=your_device_serial
bash tools/rotate/install.sh "$SERIAL"
adb -s "$SERIAL" shell am start -W -n outrun.recomp/outrun.recomp.Game
```

## Display and controls

Auto uses a 720×720 game frame with a square projection. The initial 50% render scale draws the 3D scene at 360×360. Use 1× for full 720×720 rendering. The 4:3 setting is the centered fallback. The renderer uses fixed arrays of 16 sampled textures per dimension, samplers and three uniform buffers. Texture data is decoded before upload because the driver lacks BC formats. The game uses its existing timing and physics.

The built-in pad routes through the same virtual SDL controller as the original steering ramp. D-pad directions navigate menus. Left and right steer in races, R2 accelerates and L2 brakes. A confirms, B goes back, and Start pauses. The touch overlay stays hidden on the Rotate.

## Tests

```bash
bash tools/rotate/build-probe.sh
python3 tools/rotate/test-probe.py "$SERIAL"
python3 tests/rotate/test_score.py
```

The independent test needs the screen awake. It presents 2D, 3D and cube textures with depth and blending, then checks the four quadrants at launch and after Home and resume. It has a separate package ID.

For a timed race, put `OUTRUN_ROTATE_TIMING=1` in the app's private `files/game/env.txt` before launch. Preserve any previous values and restore the file after the test. This opts into VK_GOOGLE_display_timing. Each ROTATE_DISPLAY log entry records a presentation ID, guest refresh ID and actual display timestamp in nanoseconds. Compare the same uninterrupted section with SurfaceFlinger latency observations. To score, run `python3 tools/rotate/score.py LOG FIRST_ID LAST_ID` on a single log covering that driving segment. It rejects missing IDs and counts repeated game refreshes once. The threshold is 30 displayed FPS overall and in each one-second window starting every 100 ms. Report the game clock and pauses separately. A short passing interval only establishes performance in that interval.

Use `OUTRUN_ROTATE_PLACEMENT=1` only for a separate scheduler experiment. It selects fast and slow CPU groups using capacity, since all eight cores report the same maximum frequency. The default uses Android scheduling.
