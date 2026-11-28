# OpenLoco for Android

A native arm64-v8a Android port of OpenLoco: no emulation, no Wine/Box64.
Android-specific code lives in `android/` and in small `#ifdef __ANDROID__` blocks so it can be upstreamed.

> **Original game files are required and are never bundled.** You must own Chris Sawyer's Locomotion
> (Steam or GOG) and supply its files at runtime. Only OpenLoco's own MIT-licensed `data/` and the
> OpenGraphics `objects` pack are shipped in the APK.

## Status

| Phase | State |
|---|---|
| 0. Native macOS baseline build | ✅ Builds (arm64, vcpkg static), 43/43 unit tests pass, runs with Steam game data to the main menu. |
| 1. Android toolchain & dependencies | ✅ All deps build via vcpkg (arm64-android, API 24, static libc++); `libmain.so` links (≈9 MB stripped) exporting `SDL_main` + SDL JNI. |
| 2. Android app shell (Gradle) | ✅ Debug APK builds with one command; runs on a motorola edge 60 pro (Android 17): main menu, new game, fullscreen landscape, audio, tap = click, background/resume, autosave on background. |
| 3. Game data import (SAF) | ✅ First-launch import screen; folder picked with the system picker is copied into app storage (tested: 640 files / 506 MB in 21 s, then straight into the game). |
| 4. Touch controls & UI | ✅ Gesture layer, smooth pinch zoom, auto UI scale (2.75x on a 1220 px tall phone), toolbars kept clear of rounded corners, enlarged touch targets, back button, soft keyboard. Two-finger gestures were checked by hand only. |
| 5. On-device testing | ✅ New scenario, track + station, train bought, save, app killed, reopened, save loaded intact. 40 fps (the game's fixed update rate) at ~0.9 CPU core; 33-41 fps while panning. |

## Prerequisites (macOS, Apple Silicon)

Verified on macOS 26.6, arm64.

```bash
brew install cmake ninja pkg-config innoextract openjdk@17
brew install --cask android-commandlinetools
export JAVA_HOME=$(/usr/libexec/java_home -v 17)
sdkmanager --sdk_root="$HOME/Library/Android/sdk" "platforms;android-36" "build-tools;36.1.0" "platform-tools" "ndk;30.0.16248370" "cmake;4.1.2"
```

Expected layout (sibling directories):

```
openloco-android/
├── OpenLoco/   # this repo, branch android-port
└── vcpkg/      # microsoft/vcpkg at the commit pinned by VCPKG_GIT_TAG in CMakeLists.txt
```

```bash
git clone https://github.com/microsoft/vcpkg.git ../vcpkg
git -C ../vcpkg checkout 2fb57e1c4738d4b4484d2234c886caf006612222
../vcpkg/bootstrap-vcpkg.sh -disableMetrics
```

## Phase 0: macOS baseline build

```bash
export VCPKG_ROOT="$PWD/../vcpkg"
cmake --preset macos-vcpkg-static -DVCPKG_ROOT="$VCPKG_ROOT"   # first run builds deps (~15 min)
cmake --build --preset macos-vcpkg-static
./build/macos-vcpkg-static/src/OpenLoco/Release/OpenLocoTests
open build/macos-vcpkg-static/Release/OpenLoco.app
```

## Phase 1: native Android library (no Gradle)

```bash
android/build-native.sh            # RelWithDebInfo by default; Debug / Release also accepted
# -> build/android-arm64-v8a-RelWithDebInfo/src/App/libmain.so
```

The script uses the newest NDK under `$ANDROID_HOME/ndk` (override with `ANDROID_NDK_HOME`), vcpkg at
`../vcpkg` (override with `VCPKG_ROOT`), and the overlay triplet in `android/cmake/triplets/`
(API 24, static libc++ so everything ends up in a single `libmain.so`). The first run builds all
dependencies (~10 min); vcpkg caches them afterwards.

### Android source changes (all guarded)

| File | Change |
|---|---|
| `vcpkg.json` | `benchmark`/`gtest` skipped on Android (test-only; benchmark needs API 26) |
| `CMakeLists.txt` | `-fexperimental-library` on Android too, for `std::execution::par` (NDK libc++ std::thread backend) |
| `src/App` | Builds as shared `libmain.so`; `SDL_main` entry point instead of `main` |
| `src/Diagnostics/src/LogTerminal.cpp` | Logs to logcat, tag `OpenLoco` |
| `src/Platform/src/Platform.Posix.cpp` | Data dir = `<internal>/data`; user dir (config, saves, logs) = external files dir; game files searched in `<external>/locomotion`; no lock file |
| `src/OpenLoco/src/Ui.cpp` | Don't start SDL text input at startup (would show the soft keyboard permanently) |
| `src/Version/.../Version.hpp` | Platform name "Android" |

## Phase 2: build and install the APK

```bash
android/build.sh             # -> android/app/build/outputs/apk/debug/app-debug.apk
android/build.sh --install   # also adb install -r + launch
adb logcat -s OpenLoco SDL SDL/APP SDL/ERROR AndroidRuntime DEBUG
```

Gradle (`android/`, AGP 8.13.2, Gradle 8.14.3, compile/target SDK 36, minSdk 24, arm64-v8a) builds the
top-level `CMakeLists.txt` through vcpkg. `android/cmake/ndk-chainload.cmake` exports
`ANDROID_NDK_HOME` for vcpkg because Gradle cannot set environment variables for CMake. Debug APKs
still compile native code as `RelWithDebInfo`: the software renderer is unplayable at `-O0`.

- `io.openloco.android.OpenLocoActivity` extends SDL3's `SDLActivity` (Java glue vendored from SDL
  **3.4.20**; SDL checks at startup that it matches the native library. Update both together).
- OpenLoco's `data/` and the OpenGraphics objects (both MIT) are packaged as `assets/data` and
  extracted to `/data/data/io.openloco.android/files/data` once per APK version (~0.4 s). The
  objects URL and SHA-256 are read from `CMakeLists.txt`.
- Fullscreen (immersive), landscape only, screen kept on, draws under the display cutout.
- When the app goes to the background mid-game it autosaves to `save/autosave/` and writes the
  config (SDL event watch on `SDL_EVENT_WILL_ENTER_BACKGROUND`; handling it in the event loop does
  not work because SDL blocks the game thread inside rendering).

### Release APK

```bash
android/build.sh --release   # -> android/app/build/outputs/apk/release/app-release.apk
```

Signed with the key described by a properties file kept **outside** the repository
(`../release-signing/keystore.properties` next to the repo, or `-Popenloco.signingProperties=...` /
`OPENLOCO_SIGNING_PROPERTIES`) containing `storeFile`, `storePassword`, `keyAlias`, `keyPassword`.
Without it the release APK is left unsigned. Keep the keystore backed up: updates must be signed with
the same key. License texts of all bundled components are packaged as `assets/licenses/`.

### Where things live on the device

| What | Path |
|---|---|
| OpenLoco data (extracted from APK) | `/data/data/io.openloco.android/files/data` |
| Original Locomotion files | `/sdcard/Android/data/io.openloco.android/files/locomotion/{Data,ObjData,Scenarios}` |
| Config, saves, autosaves, logs | `/sdcard/Android/data/io.openloco.android/files/` |

## Phase 4: touch controls

All in `src/OpenLoco/src/Input/TouchInput.cpp` (enabled on Android only; SDL's own touch->mouse
emulation is switched off there so each touch is handled once):

| Where | Gesture | Result |
|---|---|---|
| Buttons, title bars, scrollbars | press / drag / release | left mouse button; taps within 12 UI px of a button snap to it |
| Lists (scrollviews with a scrollbar) | tap / vertical drag / sideways drag / long-press | click / scroll / drag and drop / right click |
| Map, no tool | tap / long-press (0.4 s) / drag | click / right click / pan |
| Map, tool active | tap / long-press / drag | click / right click / left-drag |
| Anywhere | pinch / two-finger drag / two-finger tap | smooth zoom / pan / right click |
| Back button | | close error → cancel tool → close dropdown → close topmost dialog → quit-to-title prompt (nothing on the title screen) |

- Pinch scales the last frame under the fingers (UI windows drawn on top unscaled), changes the
  game's zoom level each time the ratio passes 2x / 0.5x, and settles on the nearest level on release.
- Long-press gives a short vibration and a shrinking-ring indicator.
- UI scale defaults to "auto" on Android: the largest 0.25 step not above the display density that
  keeps 412 logical px of height (the tallest fixed window). Changing it in Options makes it fixed.
- The map is drawn full screen; the top toolbar and the panels / title buttons docked to the screen
  edges keep clear of the rounded corners (`WindowInsets.getRoundedCorner`, via JNI →
  `Ui::getSafeInsets`, all zero on other platforms).
- The soft keyboard is shown while a text box has focus; the focused window is moved above it.
- Hover events are not sent for touch (a finger doesn't hover; with `toolbarAutoMenu` they reopened
  toolbar menus).
- `OpenLocoActivity` is `singleTask` and forwards the activity-level back press to the game.
- While touch is the active input, `Ui::getCursorPos/setCursorPos/setRelativeMouseMode` use the
  game's cursor (there is no SDL mouse behind a touch). A real mouse switches back.

## Phase 5: device test results (motorola edge 60 pro, Android 17)

| Check | Result |
|---|---|
| Cold start → title screen | ~25 s first launch after install (object scan), seconds afterwards |
| New scenario (Boulder Breakers), name company with soft keyboard | ✅ |
| Build railway track and a station | ✅ (toolbar → construction window → tap map) |
| Buy a train (Build Trains window, locomotive + carriage) | ✅ |
| Save (File → Save, keyboard for the name) | ✅ |
| Kill the app, reopen, Load Game | ✅ track, station, train and money as saved |
| Background (Home / Recents) and return | ✅ same process, autosave written once |
| Frame rate | 40 fps steady = the game's fixed 40 Hz update rate; 33-41 fps while panning |
| CPU / memory | ~0.55-1.0 core, ~200-300 MB RSS |

The software renderer is not a bottleneck on this phone, so no rendering changes were made. Setting
`showFPS: true` in `openloco.yml` shows the counter.

## Supplying the Locomotion files

You need a purchased copy. The folder you want is the one containing `Data/g1.DAT`.

**Steam** (Windows-only game, so the Mac client won't install it; use Valve's steamcmd).
Use Valve's tarball rather than the Homebrew cask: the cask copy breaks itself when it
self-updates ("Failed to load steamconsole.dylib"). The first launch after the self-update
may abort with a malloc error; just run it again.

```bash
mkdir -p ~/steamcmd && curl -fsSL https://steamcdn-a.akamaihd.net/client/installer/steamcmd_osx.tar.gz | tar zxf - -C ~/steamcmd
~/steamcmd/steamcmd.sh +@sSteamCmdForcePlatformType windows +force_install_dir ~/Games/Locomotion \
  +login <steam_user> +app_update 356430 validate +quit
```

**GOG** offline installer (no Windows needed):

```bash
innoextract -d ~/Games/Locomotion setup_chris_sawyers_locomotion_*.exe
# innoextract may put the game under app/
```

**On Android (normal way):** copy your Locomotion folder onto the phone (e.g. into `Download/`
over USB), open OpenLoco, tap **Select Locomotion folder** and pick it in the system picker.
`LauncherActivity` finds `Data/g1.DAT` in the picked folder (or up to two levels below it), checks
free space, copies `Data`, `ObjData` and `Scenarios` into a temporary folder and swaps it in when
complete, then starts the game. The copy in `Download/` can be deleted afterwards.

**On Android (dev shortcut):** only `Data`, `ObjData` and `Scenarios`
are needed.

```bash
D=/sdcard/Android/data/io.openloco.android/files/locomotion
adb shell mkdir -p $D
for d in Data ObjData Scenarios; do adb push ~/Games/Locomotion/$d $D/; done
adb shell chmod -R o+rX $D   # needed for release (non-debuggable) builds
```

Files pushed by adb belong to the shell user; debuggable builds can read them, release builds only
once they are world-readable. The in-app import has no such issue (the app writes the files itself).

On macOS, OpenLoco asks for the folder on first launch, or set it in
`~/Library/Application Support/OpenLoco/openloco.yml`:

```yaml
loco_install_path: /Users/<you>/Games/Locomotion
```

On first run with data, `objects could not be found`, `scores.dat could not be found` and
`too few images for bogie sprites` are logged; they are harmless.

## Notes for the Android port (findings so far)

- Upstream uses **SDL3** (3.4.x via vcpkg), not SDL2. The Android Java glue (`org.libsdl.app.*`)
  must come from the same SDL3 version as the native library.
- Dependencies: SDL3, libpng + zlib, openal-soft, yaml-cpp, fmt. gtest/benchmark are tests only;
  Breakpad is Windows-only; TBB is only needed with libstdc++ (Android uses libc++).
- Android defines `__linux__`, so it compiles `Platform.Posix.cpp`; data/user directory lookup and
  `/proc/self/exe` need Android overrides.
- `Platform::showFolderPicker` uses SDL's file dialog, and SDL3 returns "unsupported" for
  `SDL_FILEDIALOG_OPENFOLDER` on Android, so data import needs its own Storage Access Framework screen.
- `Environment.cpp` already does case-insensitive file lookup off Windows (`findSimilarFile`).
- `<execution>` parallel algorithms work with NDK libc++ via `-fexperimental-library` (std::thread backend).
- LTO is off on Android: CMake's IPO check tries `-fuse-ld=gold`, which the NDK no longer ships. Possible later speed-up with lld.

## Known issues

- **Train placement by touch is fiddly:** windows such as the trains list cover most of a phone
  screen at 2.75x, so placing a vehicle on track can need closing windows first.
- The soft keyboard height is not known to SDL; the focused window is lifted to the top 38% of the
  screen.
- Installs whose config was written before Phase 4 keep `scale_factor: 1`; change it in Options or
  clear app data (`scale_factor: 0` = automatic).
- If the game files disappear while the game is running (or `OpenLocoActivity` is started directly),
  the native "Unable to automatically detect" dialog appears and the game exits; SDL3 cannot show a
  folder picker on Android. Launching from the icon goes through the import screen.
- Saves, logs and config written by the game under `Android/data/.../files` cannot be read with
  `adb pull` or `run-as` on Android 17 (the storage layer gives them app-only permissions). Files
  pushed with adb are fine. An in-app "export saves" option is needed.
- LTO is disabled on Android (CMake's IPO check uses `-fuse-ld=gold`, which the NDK no longer has).
- `TileManagerTest.DefragmentTilePeriodicCompactsTilePointerBackward` crashed once (SIGBUS) in ~30
  macOS test runs; it is unrelated to the Android changes and looks like an intermittent upstream
  test.

## TODO

- [x] Run the macOS build with real game data to the main menu
- [x] Phase 1: libmain.so for arm64-v8a
- [x] Phase 2: Gradle app shell, assets, lifecycle
- [x] Phase 3: SAF import screen
- [ ] "Re-import game files" option (currently: clear app data)
- [x] Phase 4: touch controls, UI scale, keyboard, back button
- [x] Phase 5: full play test on device, performance
- [ ] Export / import saves via SAF
- [ ] Release signing config and a release APK / AAB
- [ ] x86_64 ABI for the emulator (add to the triplets and `abiFilters`)
- [ ] Re-enable LTO with lld
- [ ] Upstream: split into PRs (build, platform layer, touch input, Android shell)
