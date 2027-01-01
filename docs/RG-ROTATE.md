# OutRun on the RG Rotate

[Deutsche Anleitung](RG-ROTATE-DE.md) · [Controls](#display-and-controls) · [Sustained test](#sustained-test-on-stock-android) · [Compiler profile](#local-profile-guided-optimization)

This target builds the Android ARM64 fork at `5f64eae` (0.9.4) for Android 11 or later. It uses the device's Vulkan driver. Keep your package, generated C++, profiles, signing key, runtime files, and APK private.

## Local build on Apple Silicon

Use a separate build directory on a case-sensitive volume with symlink support, a path without spaces and adequate free space. The tested host used a case-sensitive APFS volume mounted at `/Volumes/OutRunBuild`. Set `OUTRUN_ROOT` to an existing directory on your own build volume. Keep the same path for subsequent builds. The host SDK build currently targets macOS 26.0.

A fresh checkout needs Git, CMake 4, Ninja, Python 3.11+, Apple Clang, Homebrew LLVM, JDK 17, Android SDK 35, platform-tools, build-tools 35.0.0, NDK 29.0.14206865 and Android SDK CMake 3.22.1 for DXC. See [environment.sh](../tools/rotate/environment.sh) for paths. The APK targets ARM64 with API 30 as the minimum.

From the checkout, pass the path to your own XBLA base-game file, inside the title's 000D0000 folder. The importer refuses a mismatched executable and leaves the original package alone.

```bash
export OUTRUN_ROOT=/Volumes/OutRunBuild
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export PATH="$ANDROID_HOME/platform-tools:$PATH"
bash tools/rotate/build.sh all "/path/to/58410968/000D0000/BASE_GAME_FILE"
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
bash tools/rotate/check-arm64.sh "$SERIAL"
bash tools/rotate/build-probe.sh
python3 tools/rotate/test-probe.py "$SERIAL"
python3 -m unittest discover -s tests/rotate
```

The ARM64 checks compile with the Android NDK and run in a temporary directory on the selected Rotate. They test the CPU code and mock the Vulkan calls. They do not need the game or run a benchmark.

The independent graphics test needs the screen awake. It presents 2D, 3D and cube textures with depth and blending, then checks the four quadrants at launch and after Home and resume. It has a separate package ID.

For a timed race, put `OUTRUN_ROTATE_TIMING=1` in the app's private `files/game/env.txt` before launch. Preserve any previous values and restore the file after the test. This opts into VK_GOOGLE_display_timing. Each ROTATE_DISPLAY log entry records a presentation ID, guest refresh ID and actual display timestamp in nanoseconds. Compare the same uninterrupted section with SurfaceFlinger latency observations. To score, run `python3 tools/rotate/score.py LOG FIRST_ID LAST_ID` on a single log covering that driving segment. It rejects missing IDs and counts repeated game refreshes once. The threshold is 30 displayed FPS overall and in each one-second window starting every 100 ms. Report the game clock and pauses separately. A short passing interval only establishes performance in that interval.

Use `OUTRUN_ROTATE_PLACEMENT=1` only for a separate scheduler experiment. It selects fast and slow CPU groups using capacity, since all eight cores report the same maximum frequency. The default uses Android scheduling.

For a read-only capture, start the game with timing enabled and run the following from the checkout as the race loads. Choose a new directory each time. The script checks the model, identifies the game's SurfaceView, saves a rolling SurfaceFlinger sample every second and pulls the current game log. It never records the display or changes input. Inspect the log for the first and last presentation IDs that bound the driving section.

```bash
python3 tools/rotate/capture.py "$SERIAL" 110 private/run-01
grep 'Game: stage' private/run-01/race.log
python3 tools/rotate/score.py private/run-01/race.log "$FIRST_ID" "$LAST_ID" --surface private/run-01
```

The optional surface comparison deduplicates overlapping Android latency snapshots and compares actual display timestamps. Use `full_coverage` to distinguish a complete match from partial overlap. Each sample in `sys.log` records the latest valid presentation timestamp from the corresponding layer snapshot. Compare changes in `pswpin`, `pswpout`, major faults and allocation stalls across consecutive samples near a slow second. These are cumulative system-wide counters. A spike alone cannot identify the app responsible. The less frequent PSS and swap PSS samples describe the game process. Timing logs and screenshots belong under the ignored `private/` directory.

For the standard left-fork comparison, use `python3 tools/rotate/palm.py private/run-01`. It selects the same 87-second stretch from the stage marker, requires Bay Area and a complete SurfaceFlinger match and reports the gate time. A pause, a shorter run or a different route needs separate analysis. A pass here only covers this section.

To score whole attempts, launch with timing enabled and start this capture before the first countdown. Use a fresh game launch and a new output directory. In this example 600 seconds is a timeout. The capture ends automatically after the first driving interval and two more layer samples.

```bash
python3 tools/rotate/capture.py "$SERIAL" 600 private/run-02 --attempts 1
python3 tools/rotate/races.py private/run-02
```

For multiple races raise both the timeout and attempt count. The capture is read-only. Drive normally and return to the menu or ranking screen after each race. Pausing, omitting a boundary, or failing the SurfaceFlinger comparison invalidates the combined measurement. `races.py` brackets each pair of driving markers with at least 250 ms on either side in the log to allow for delayed presentation reports. FPS uses the driver's actual display times. The result includes the outcome, so a timeout can establish frame rate for that attempt without counting as a route finish. Keep the sum of driving intervals separate from the duration of the entire session.

For comparisons, `slowest_second` and the counts in the table sample a one-second window every 100 ms. For acceptance, `exact_low` tests every possible drop in the count by moving the start to each displayed frame. A shortfall between grid points counts as a failure. The first minimum is `exact_start_s` seconds into the sample. Confirm the full interval was captured and the surface comparison matched before treating a pass as valid.

## Hardware test record

The test unit reported RG Rotate, T618, Android 12, kernel 5.4.161, 4 KiB pages, 2,593,628 KiB visible RAM and Mali-G52 Vulkan 1.1.191 (driver 0x08800000). The Android base is `5f64eae` and the SDK is `3eb9b51`. All dependency pins are in [fetch.sh](../tools/rotate/fetch.sh). The installed game used title 58410968 revision 0.0.1.5. The initial transfer verified 3,396 files. Updates used the same signature.

The standalone Vulkan test passed launch and resume at 720×720. The real game reached the title, car and transmission selectors, race options, music selection, Palm Beach and Bay Area. The original fixed-array shader conversion failed to compile 114 shaders. Resolving their unit indices at translation time eliminated those failures in these runs.

### Measurements

Single-player F50 with a temporary input script holding the accelerator, original traffic and collisions. Each row covers approximately 87 seconds from 7.52 seconds after the Palm Beach stage marker through the left route into Bay Area. Scene scale was 50%, MSAA 1×, BC decoding on CPU, one reflection face every other frame, static geometry checked every eight frames. We kept the normal game clock and Android system settings. Runs used different cache states and separate starts, so these are observations from individual runs.

| Build or setting | Presentation IDs | Mean FPS | Lowest 1 s FPS | 95th percentile gap | Longest gap | Peak sampled PSS | Battery sensor |
|---|---|---:|---:|---:|---:|---:|---:|
| Initial working renderer | 1890–4160 | 26.1 | 3 | 66.4 ms | 696.9 ms | 551 MiB | 32.0–32.5 °C |
| Descriptor reuse, dynamic uniforms, smaller vertex pool | 2581–5281 | 31.0 | 10 | 49.8 ms | 331.8 ms | 534 MiB | 32.9–34.5 °C |
| ARMv8.2 game code and frame statistics | 1950–4340 | 27.5 | 9 | 49.8 ms | 398.2 ms | 537 MiB | 32.9–33.1 °C |
| Same build with drawing thread on cores 6 and 7 | 1709–3995 | 26.2 | 7 | 49.9 ms | 331.9 ms | 555 MiB | 33.2–33.3 °C |
| Earlier texture eviction and staggered checks | 2011–4453 | 28.0 | 16 | 49.8 ms | 116.1 ms | 483 MiB | 33.2–33.9 °C |
| Reuse texture lookups and disable SDL polling sentinel | 1760–4268 | 28.8 | 19 | 49.8 ms | 116.1 ms | 544 MiB | 33.3–33.4 °C |
| Train on a race and rebuild with the profile | 2135–5020 | 33.1 | 22 | 49.8 ms | 99.6 ms | 539 MiB | 33.2–34.2 °C |
| Same profile, skip unused texture units | 1833–4500 | 30.6 | 20 | 49.8 ms | 116.1 ms | 538 MiB | 33.3–33.4 °C |
| Reuse reflection faces before building their draw lists, native indexed draw experiment | 1800–4702 | 33.3 | 21 | 49.8 ms | 99.7 ms | 531 MiB | 33.4 °C |
| Same settings with direct local function calls | 1779–4729 | 33.9 | 22 | 49.8 ms | 99.6 ms | 534 MiB | 33.4 °C |
| ARM matrix, constant updates and copies, reuse draw storage | 1797–4889 | 35.5 | 24 | 33.3 ms | 99.6 ms | 555 MiB | 33.3–33.4 °C |
| Fresh profile with ARM optimizations | 2117–5391 | 37.6 | 25 | 33.2 ms | 83.0 ms | 538 MiB | 33.2–34.1 °C |
| Reuse Vulkan state within each command buffer, previous profile | 2050–5258 | 36.8 | 25 | 33.3 ms | 83.0 ms | 547 MiB | 33.4 °C |
| Vector uniform copies, prior profile, warm device | 1780–4861 | 35.4 | 23 | 33.3 ms | 99.6 ms | 557 MiB | 33.3 °C |
| Fresh profile and 34 FPS limit | 2016–4916 | 33.3 | 28 | 33.4 ms | 83.0 ms | 543 MiB | 33.3–34.1 °C |
| 360×360 output trial, uncapped, empty Vulkan cache | 2231–5460 | 37.1 | 25 | 33.3 ms | 116.1 ms | 528 MiB | 33.3–33.4 °C |
| Limit only during driving, 33 FPS, 720×720 | 2473–5295 | 32.4 | 27 | 49.7 ms | 83.0 ms | 527 MiB | 33.4–33.5 °C |
| Vertex copy trial, 34 FPS while driving | 2404–5225 | 32.4 | 24 | 49.8 ms | 83.0 ms | 500 MiB | 33.3–33.4 °C |
| Reuse material descriptors between submissions, 34 FPS while driving | 2429–5307 | 33.1 | 26 | 49.8 ms | 83.0 ms | 528 MiB | 33.3–33.4 °C |
| Reuse the presenter pipeline, ARMv8.2 and transforms, uncapped | 2461–6102 | 41.8 | 23 | 33.2 ms | 99.5 ms | 548 MiB | 33.3–33.6 °C |
| Native renderer with SDK presentation only, uncapped | 2537–6124 | 41.2 | 21 | 33.2 ms | 132.8 ms | 490 MiB | 33.5–33.6 °C |
| Same APK, 34 FPS driving limit | 2534–5457 | 33.6 | 28 | 33.2 ms | 66.4 ms | 490 MiB | 33.5–33.6 °C |
| Cached vertex layouts and shader slots, sampler lookup changes, 34 FPS | 2446–5401 | 33.9 | 31 | 33.2 ms | 99.6 ms | 489 MiB | 32.4–33.4 °C |
| Same APK, bounded recovery at 34 FPS | 2452–5418 | 34.0 | 31 | 33.2 ms | 83.0 ms | 490 MiB | 33.4–33.6 °C |
| Refreshed profile, 34 FPS with recovery off | 2455–5409 | 33.9 | 31 | 33.2 ms | 83.0 ms | 499 MiB | 33.3–33.6 °C |
| Same game library with precise SDK waits | 2456–5410 | 33.9 | 31 | 33.2 ms | 83.0 ms | 498 MiB | 33.5–33.6 °C |

SurfaceFlinger matched all 2,509, 2,886, 2,668, 2,903, 2,951 and 3,093 presentations respectively for the six rows following texture eviction. The compiler discarded stale counts in four functions after the shader changes. The unit test and independent disassembly agreed for 370 cached shader modules, with at most four sampled slots per module. The first run with this change was slower, so it needs a matched profile comparison.

The native draw trials, including the ARM math run, used `OUTRUN_ROTATE_NATIVE_DRAW=1` in the temporary `env.txt`. This skips Xenos packet generation for two indexed draw call sites while the native device owns rendering. Starting with the build with the optional frame limit, native packet elision is the Rotate default. Set `OUTRUN_ROTATE_NATIVE_DRAW=0` for standard packet processing. Reflection reuse only skips a face renderer when the existing cube has already been accepted for reuse and the guest loop index agrees with the resolve order. Both runs entered Bay Area at 1:21.39 on the race clock. The slowest section was still near 30 seconds.

With the refreshed profile, all 3,275 display timestamps matched, including the 83 ms gap. The slowest one-second window started 29.7 seconds into the sample. Of 862 overlapping windows, 27 contained fewer than 30 new frames, down from 95 on the preceding build. The starts clustered at 29.3–30.3, 30.9–31.5, 35.3–35.9 and 81.7–81.8 seconds. Bay Area started at 1:21.36 on the game clock. The score tool reports these counts and the first minimum relative to the selected interval. Adjacent windows overlap by 900 ms.

The Vulkan state experiment keeps pipeline, viewport, scissor, stencil and blend state per recording. Run `bash tools/rotate/sdk.sh renderer` to apply the updated Plume patch before rebuilding. The initial result using a profile from before the change was 52 windows below 30 FPS with all 3,209 presentations confirmed. Six functions lost profile information, so the timing includes that compiler change. A separate local-register code generation trial froze on the car selector and was removed. It has no valid race measurement.

The unpaced vector copy test matched all 3,082 presentations. It missed 30 FPS in 91 of 861 windows. This trial reused the earlier compiler profile. The fastest cores reported a 1,228,800 kHz maximum in every one-second sample during the drive. The live SoC reading was around 84 °C while the battery reported 33.3 °C. With the game closed, the maximum returned to 2,002,000 kHz. Neither the clock limits nor the Android thermal controls were modified.

The Rotate build now targets 34 FPS while driving to leave the processor some idle time. This choice produced the fewest slow windows in the paired test with SDK presentation only. The race clock and physics keep running normally. The menus and grid retain the game's own timing. Set `rotate_driving_limit = 0` in the app's `outrun.toml` for the original 60 Hz target, or choose 30 through 59 to set a different limit. Restart the game to apply changes. This option is separate from the desktop frame interpolation setting.

For temporary comparisons, `OUTRUN_ROTATE_LIMIT` in the game's `env.txt` takes precedence. Use `OUTRUN_ROTATE_TIMING=1` to collect display timestamps. The experimental `OUTRUN_ROTATE_RECOVERY=1` shortens the following wait after a small overrun, while leaving at least one display refresh between wake targets. It resets the schedule after a missed interval. It is off by default.

The 34 FPS test matched all 2,901 presentations. Only 15 of 861 windows fell below 30 FPS, clustered near the harbor (30.9–32.6 s) and stage change (82.3–83.0 s). Big-core ceilings ranged from 1,228 to 1,872 MHz. The limit also ran during menus and the starting grid in this test. Stage 2 took 90.59 seconds from the stage marker and showed 1:21.40 in the game. This is about 1.2 seconds longer in wall time than the uncapped comparison. This version of the limiter was retired after the grid timing test.

The limit now applies only while the race clock is running. With timing enabled, the log marks these intervals with `ROTATE_DRIVING`. The two trials at 33 and 34 FPS reached stage 2 in 89.36 and 89.39 seconds from the stage marker, with 1:21.39 and 1:21.36 on the game clock. SurfaceFlinger confirmed all 2,823 and 2,822 presentations. The tests missed 30 FPS in 34 and 87 of 861 windows respectively. In the vertex trial the fast cores spent the driving interval at the 1,228 MHz ceiling. These runs do not establish an improvement from the vertex code.

Using 360×360 for the final Android surface hurt small type and still missed 30 FPS in 46 of 861 windows. All 3,230 timestamps matched. Keep the final surface at 720×720.

Rechecking the recorded frames at every possible start gave exact lows of 25 (fresh ARM profile), 24 (Vulkan state), 23 (vector uniforms), 28 (first 34 FPS test), 25 (360×360 output), 26 (33 FPS while driving), 24 (vertex trial) and 25 (persistent descriptors). None of these Palm Beach runs qualifies for a 30 FPS minimum.

### Vertex and descriptor checks

The Rotate caches host formats, offsets, stream order and fetch strides for the current vertex shader inputs. A change to the live fetch words reparses the inputs and rebuilds the layout. Draws still resolve buffer addresses, endian mode, replacement strides and explicit declarations dynamically. The host test checked 10,000 randomized changes with repeated and missing streams under AddressSanitizer and UndefinedBehaviorSanitizer.

An ARM64 host comparison against the ordinary vertex decoder matched 18,432 buffers covering offset inputs, variable counts, padding, byte orders and formats. Tightly packed, directly compatible layouts use a contiguous word swap. Components requiring conversion or remapping still use the ordinary decoder.

The renderer can keep descriptor sets between submissions in the same frame slot. A set already used by a draw stays immutable until the slot fence completes. A fresh texture assignment carries a new ID so the driver can recycle an image view handle safely. The mock test covers repeated binds, handle reuse, collisions exceeding one pool and allocation failure. The game test reached Bay Area at 1:21.41, with 2,879 matched presentations and 52 of 861 windows under 30 FPS. The lowest window began at 29.6 s. Three of the periodic samples had a 1,482 MHz big-core limit and the rest were 1,228 MHz.

On the Rotate the shared shader constant block always maps each of the four arrays to slots 0 through 15. Only registers c16 through c18 change. Cache lookups now read these 48 bytes and construct the original 512-byte block only on a miss. The on-device test reproduced all 512 bytes on 10,000 synthetic blocks, including the zero padding and surrounding guards. Nine standalone ARM64 tests passed. A separate low-priority timing loop on the Rotate with one upload in 32 draws took a median 176.5 ns for the old packing and lookup key and 40.6 ns for the shorter version across five repetitions. This isolates a single operation. It does not measure race performance.

The sampler lookup now combines the image identities and sampler handles in two accumulators. Every hit still checks all views, IDs and samplers. A mock draw changing only the sampler in the final unit passed on the host and the Rotate, alongside the pool and image lifetime tests. For 256 synthetic materials with one to four active slots, the median time per bucket calculation dropped from 222.7 ns to 69.1 ns in five isolated ARM64 timing passes. These timings do not include Vulkan commands. The rebuilt release reused an older profile, so Clang discarded mismatched counters for 49 functions in the renderer translation unit. In-game measurement and a new compiler profile are pending.

### Driver pipeline cache

Run `bash tools/rotate/sdk.sh renderer` before rebuilding from an older checkout. The driver now shares a Vulkan pipeline cache across workers and saves it in the game's private directory as `rotate-vulkan.bin`. Leave this file on the device. It is generated from local shaders, validated against the device and driver cache UUID and limited to 32 MiB. A rejected cache falls back to a clean build.

The first run saved 2,936,665 bytes and warmed 589 pipelines in 14.3 seconds. On the next launch, even after an APK update, the driver accepted the entire cache and warmed the same set in 0.2 seconds. Earlier builds took 25–30 seconds of background work. This saves CPU time during the intro. The title still appeared about 22 seconds from launch on both cache tests.

Test the disk and driver fallback paths on the host with the vendored headers.

```bash
p=out/dependencies/plume/contrib
for test in pipeline_cache vulkan_bindings; do
  clang++ -O2 -std=c++20 -Isrc -I"$p/volk" -I"$p/Vulkan-Headers/include" "tests/rotate/$test.cpp" -o "$OUTRUN_ROOT/$test" || exit 1
  "$OUTRUN_ROOT/$test" || exit 1
done
```

### Presenter and CPU build checks

The game renderer and the SDK presenter have separate pipelines. With the game cache warm, a 14 s harbor profile still attributed 5.44% of the process's sampled user CPU time to `CreateGuestOutputPaintPipeline` on SDLThread. Of 24,505 samples, 12.4% had incomplete call chains. In ReXGlue 0.9.0 the format checked before reusing a pipeline was never recorded after creation. This caused repeated waits, destruction and shader compilation.

Apply `sdk-rotate-paint.patch` through the normal `sdk.sh prepare` and `sdk.sh android` steps before rebuilding the APK. Successful creations record the swapchain format. Format changes still trigger the existing wait and rebuild. With timing enabled, check `ROTATE_PAINT_PIPELINE` in the game log. Consecutive draws with the same effect and format should reuse the pipeline.

The SDK's target helper also appended `-march=armv8-a` after the Rotate build's explicit CPU flags. The Rotate targets now omit that override when a specific architecture was requested. In the generated Ninja rules, verify that the game, hooks, native renderer and Plume use the intended final `-march`. On this unit the CPU flags include `atomics`, `asimdhp` and `asimddp`.

With all three changes, the harbor passed at an exact minimum of 33 FPS through the first 38 seconds. The full 87.09-second run missed 30 FPS in 15 of 861 sampled windows. The lowest began at 47.12 seconds, when the big cores were limited to 1,228 MHz and the game's swap PSS had risen from 49 to 255 MiB within 13 seconds. The log shows one presenter pipeline creation. All 3,640 displayed frames matched SurfaceFlinger. Bay Area started at 1:21.42, 89.37 seconds from the stage marker. The compiler discarded stale counts for five changed functions.

Two presentation IDs were absent. Both gaps spanned a single refresh (16.59 and 16.60 ms). The timing tool counts only observed, distinct refreshes. An interior ID gap requires complete, matching SurfaceFlinger data and at most 17.5 ms between its neighbors on the Rotate. Missing endpoints, longer gaps or incomplete independent coverage still reject the run.

A separate interval from the same run covers the first 69.07 seconds of Bay Area, presentation IDs 5898–8998. The two samples overlap around the gate. All 3,099 displayed timestamps matched Android and two skipped IDs were excluded. Mean 44.85 FPS, exact low 35 FPS, 95th percentile 33.2 ms, longest gap 83.0 ms. This section passed the minimum while the overall run fell short. This was the left fork, with no steering. The run did not verify a finish.

### Avoiding duplicate graphics memory

The native renderer takes over at frame 1. The Rotate previously initialized the SDK's Xenos renderer as well, including its 512 MiB shared-memory buffer on this device. The Rotate build now requests the SDK command reader and presenter alone when `gpu_native` is enabled. The SDK still handles ring reads, interrupts and the guest frame counter. The separate native renderer handles draws and copies. Set `OUTRUN_ROTATE_NATIVE_ONLY=0` in the local test environment to bring back the full Xenos renderer for comparison or troubleshooting. Use the full path for SDK GPU trace replay.

After applying `sdk-rotate-native.patch`, the test ran with the previous game's identical native library and the switch set manually. It reached Bay Area at 1:21.37 and displayed the full square HUD, bridge and traffic. All 3,587 frames matched SurfaceFlinger over 87.09 seconds, with a single skipped presentation ID. The peak sampled process PSS fell from 548 to 490 MiB. Android's system-wide available memory stayed above 814 MiB during the capture. A driver allocation and an app PSS sample measure different things.

There were 36 of 861 windows below 30 FPS. The harbor dropped to 26 FPS around 29.6 s with the fast cores limited to 1.23 GHz and no swap I/O in the following sample. The lowest second started at 42.0 s, coinciding with 5,550 pages swapped in, 5,239 swapped out and four allocation stalls across Android. These counters do not isolate the cause. The memory savings alone did not establish a stable frame rate.

The same APK with `OUTRUN_ROTATE_LIMIT=34` reached the gate at the same 1:21.37 game time. All 2,924 distinct frames matched SurfaceFlinger over 87.09 seconds, 96.24% of gaps were within 34 ms and 3 of 861 windows fell below 30. The lowest grid sample was 29. The exact low was 28 FPS at 29.68 s. Process swap PSS stayed under 1 MiB. This result misses the target even though the 34 FPS limit substantially reduced the frequency of slow windows on this run.

### First passing Palm Beach sample

At `ff5d9be` the 87.09-second comparison met 30 FPS for the first time. SurfaceFlinger confirmed all 2,956 timestamps, with no skipped presentation IDs or repeated guest frames. The 100 ms grid had a low of 32 across 861 windows. The lowest exact count was 31 at 64.44 s. The gate arrived 89.31 seconds after the stage marker, with 1:21.37 on the race clock. Of the display intervals, 97.77% were within 34 ms. A 99.6 ms gap was still visible in the trace.

This run started after a long idle period. The sampled SoC temperature rose from 45.7 to 63.6 °C. All 19 samples showed a 1,872 MHz limit on CPU 6. The test used the previous compiler profile, so it cannot isolate the effect of the latest renderer changes or establish the minimum on a warm device.

A second run enabled `OUTRUN_ROTATE_RECOVERY=1` on the same APK. The SoC sensor ranged from 62.8 to 76.0 °C. All 2,967 presentations matched over 87.11 s. The exact low was again 31 at 64.43 s. The gate time was 1:21.38, 98.58% of gaps were within 34 ms and the longest gap was 83.0 ms. This single comparison does not establish a repeatable advantage.

### Alertable waits

The SDK's alertable wait loop checks for callbacks at most a millisecond apart while the thread is asleep. Rounding the remaining time down to whole milliseconds made a thread poll during the final fraction of each wait. The Rotate patch keeps the steady clock's precision for the internal condition waits. The public timeouts, callback checks and handling of infinite waits are unchanged.

Run `bash tools/rotate/check-arm64.sh "$SERIAL" --runtime` after installing the APK. In addition to the standalone tests, this runs signal, timeout, auto-reset and multi-event checks against the installed SDK. It reports thread CPU time as well as elapsed time for one hundred 5 ms alertable waits. Run it outside timed races.

On this unit the original runtime used 61.87 ms of thread CPU during 502.21 ms elapsed. With the patch the same probe used 4.87 ms during 509.35 ms. Both passed the functional checks. The two signed APKs used the same compiler profile. Only `librexruntime.so` differed among the packaged files outside signing metadata.

### Two complete attempts on the left fork

Both builds used a fresh 88-second race profile with 17,975 functions. LLVM discarded counts for the swap hook, which contains a training-only call. Both used the default 34 FPS driving target with recovery off. In the 87-second Palm Beach comparison above, Android confirmed 2,955 frames in each run and the race reached Bay Area at 1:21.38 both times. The PSS and temperature columns cover the entire capture, including Bay Area and the return to the menu.

The table below uses `races.py` over the entire attempt from the start line through the return to the main menu. The accelerator was held with no steering. Both runs timed out in Bay Area. All display timestamps matched SurfaceFlinger with no skipped presentation IDs, repeated guest frames or one-second windows below 30 FPS. The game wrote its save at the end of the first attempt. The updated APK read it at the title screen.

| SDK | Presentation IDs | Matched frames | Marker duration | Race clock | Mean FPS | Lowest 1 s FPS | Gaps ≤34 ms | p95 gap | Longest gap |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Original waits | 2461–8751 | 6,291 | 184.859 s | 3:04.86 | 33.92 | 31 | 98.25% | 33.2 ms | 99.5 ms |
| Precise waits | 2463–8751 | 6,289 | 184.818 s | 3:04.82 | 33.92 | 31 | 98.09% | 33.2 ms | 83.0 ms |

The GPU command thread spent 12.08% of one core in the first run and 1.97% in the second, measured using changes in the thread's user and kernel CPU ticks over 51.18 s and 51.17 s beginning about 21 s into driving. The CPU saving is measurable even though the two attempts had the same frame rate. The SoC sensor peaked at 79.6 and 81.2 °C respectively, with a CPU 6 ceiling of 1,872 MHz throughout the samples.

### Sustained test on stock Android

The build with precise SDK waits passed the 30 FPS minimum in one 24:27 session. The seven race intervals totaled 21:30 by the game's start and end markers. They include the post-timeout sequence until the main menu. The tests used the F50, automatic transmission and normal traffic. The scripted controller held the accelerator. Short pulses to the right in Palm Beach selected National Park. Without steering the car went left to Bay Area. All attempts timed out on stage 2. No countdown hold, guest speed change, frame interpolation or system tuning was used.

The 34 FPS driving target, 720×720 output, 360×360 scene and 1× MSAA stayed fixed. The APK used a local compiler profile. The observed mean was 33.93 FPS. SurfaceFlinger confirmed 43,906 distinct displayed frames, with zero skipped presentation IDs or repeated guest refreshes in the scored intervals. All 12,874 grid windows met 30 FPS. Checking every possible one-second window gave a minimum of 30 at 151.75 s in the final attempt, which started 21:22 after the first. Its grid minimum was 31.

| Attempt | Second stage | Presentation IDs | Frames | Mean FPS | Lowest 1 s FPS | p95 gap | Longest gap | Gaps ≤34 ms |
|---|---|---|---:|---:|---:|---:|---:|---:|
| 1 | National Park | 2458–8702 | 6,245 | 33.91 | 31 | 33.2 ms | 99.5 ms | 98.37% |
| 2 | Bay Area | 10368–16659 | 6,292 | 33.93 | 31 | 33.2 ms | 83.0 ms | 97.79% |
| 3 | National Park | 18384–24631 | 6,248 | 33.93 | 31 | 33.2 ms | 83.0 ms | 98.38% |
| 4 | Bay Area | 26224–32515 | 6,292 | 33.93 | 31 | 33.2 ms | 99.5 ms | 98.17% |
| 5 | National Park | 34084–40330 | 6,247 | 33.92 | 31 | 33.2 ms | 99.4 ms | 98.45% |
| 6 | Bay Area | 41927–48218 | 6,292 | 33.93 | 31 | 33.2 ms | 83.0 ms | 97.68% |
| 7 | Bay Area | 49832–56121 | 6,290 | 33.93 | 30 | 33.2 ms | 99.5 ms | 97.46% |

Across all attempts 98.04% of gaps were within 34 ms. The 95th percentile was 33.2 ms. There were 24 gaps of 82 ms or more and the longest was 99.5 ms. An occasional visible stutter remains possible even at the measured minimum.

Peak sampled PSS was 516 MiB. The SoC sensor ranged from 66.4 to 89.0 °C and the battery sensor from 33.3 to 33.6 °C. Across 247 samples CPU 6 reported a maximum allowed frequency of 1,872 MHz 240 times, 1,742 MHz five times, 1,536 MHz once and 1,228 MHz once. The lowest clock ceiling occurred at 15:35:21 UTC in the last Bay Area run, about one minute before the lowest FPS. These measurements cover the tested routes and settings on one device.

An independent check of the raw SurfaceFlinger timestamps found that the slowest span of 30 successive frame intervals was 979.004 ms, during attempt 7. The test excluded the menus between attempts.

### Time Attack

A separate launch selected Time Attack with the normal F50. With the accelerator held and no steering it reached Bay Area at 1:27.19 and returned to the menu at 2:57.50. Presentations 3347–9389 matched all 6,043 frames in SurfaceFlinger. The mean was 33.93 FPS with a 31 FPS minimum. Of the display intervals, 98.13% were within 34 ms. The 95th percentile was 33.2 ms and the longest gap was 99.5 ms.

Neither mode reached the third stage or a five-stage finish with these inputs. Later stages remain unverified. After testing, the installed APK matched the signed local build. The original configuration matched the backup byte for byte and the temporary environment, input and training files were absent.

### Guest math checks

The ARM math test entered Bay Area at 1:21.38, with 96.1% of displayed intervals under 34 ms. A separate diagnostic run set `OUTRUN_ROTATE_VERIFY=1` to compare the ARM results to the original code while playing. The main thread logged 4.4 million matching matrix products and 9.6 million matching constant updates up to the harbor, with no mismatch reported. This diagnostic uses the original routines for output. Disable it for timing.

The next version also checks three-component point and normal transforms. The Rotate verified 3.1 million points, 1.6 million normals, 6 million matrices and 13.8 million constant updates on the main thread through 40 seconds of driving. The log reported no mismatch and exactly one final pipeline creation for effect 0, format 37, across 4,170 displayed frames. The verification launch was separate from the scored run.

On an ARM64 development machine, check aliasing, arithmetic and cache collisions with the following commands.

```bash
for test in guest_math constant_cache vertex_layout pacer; do
  clang++ -O3 -std=c++23 -Isrc "tests/rotate/$test.cpp" -o "private/$test" && "private/$test" || exit 1
done
```

The default profile prioritizes the slowest seconds and shorter stalls. Android schedules the threads. The game uses the Android base's ARMv8 instruction selection with Cortex-A75 tuning. Old textures are eligible for release after 360 unused frames. During a race, large DXT scene textures with 30 unchanged checks in a row are checked once every four frames. Their first rewrite may appear up to three frames late. Checking resumes immediately after a gap or detected rewrite. Use `rotate_texture_interval = 1` in the app's `outrun.toml` for a check on every frame. HUD and controller atlases stay on the original path.

The texture eviction build displayed 2,443 distinct game frames in 87.076 seconds with no repeated refresh IDs. All timestamps matched the game layer in SurfaceFlinger. The initial renderer had 77.85 seconds of overlapping SurfaceFlinger data, with all 2,041 timestamps matching in that overlap. The other comparisons also had full coverage. PSS is the highest periodic sample reported by Android, including proportional swap. The temperature readings come from the battery sensor. Early runs only read the battery sensor. New captures also sample the CPU frequency limit and current hardware temperatures when Android exposes them.

The texture eviction run entered Bay Area at 1:21.40 on the race clock, 89.38 seconds after the initial stage marker including the grid and countdown. The screen showed the stage-clear message and the bridge. A hitch was logged at race time 0:29.60. The 30 FPS minimum failed in the first stage. This early test used automatic throttle without steering. The later sustained test above covered both first forks. The device opened SDL audio at 48 kHz. Listening quality, simultaneous physical button presses and the 4:3 fallback still need a handheld play test. An earlier build showed slight edge clipping on the post-race course map.

### Controls and lifecycle

A separate run used normal input with the timing and test files removed. Android gamepad events opened the main menu with Start and reached Palm Beach with A. Holding R2 moved the car off the grid to 63 km/h. The check also sent Left and L2, though the steering curve and braking distance were not measured. Start opened Pause and A returned to the race. Pressing Home and bringing the activity back restored the same race with a visible picture. The log recorded a 3.4 s gap while the activity was away. This gap is outside the performance samples. The test ended with the app stopped and normal input restored.

### Local profile-guided optimization

Use this optional flow when the game and renderer are both working. A training APK is slower and is only for collecting compiler counters. Launch a normal race, start driving and continue past 88 seconds of driving time. This build resets its counters at the start of driving and writes one private profile once the race clock reaches 88 seconds. Keep the game open until the profile has been copied. Use a single checkout, NDK and compiler flags for both passes.

```bash
OUTRUN_ROTATE_PGO=TRAIN bash tools/rotate/build.sh apk
bash tools/rotate/install.sh "$SERIAL"
adb -s "$SERIAL" shell am start -W -n outrun.recomp/outrun.recomp.Game

# After driving, merge the profile with the NDK's matching llvm-profdata.
profile=$(bash tools/rotate/merge-profile.sh "$SERIAL") || exit 1
OUTRUN_ROTATE_PGO="$profile" bash tools/rotate/build.sh apk
bash tools/rotate/install.sh "$SERIAL"
```

The merge script checks the most recent log for a successful dump and returns a unique absolute path under `private/profiles`. Keep both profile formats local. A plain `bash tools/rotate/build.sh apk` resets the CMake profile setting. Never time a training APK. Compare the rebuilt release on the same road using actual presentation timestamps.
