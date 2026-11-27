# OpenLoco for Android (work in progress)

A native arm64-v8a Android port of OpenLoco: no emulation, no Wine/Box64.
Android-specific code lives in `android/` and in small `#ifdef __ANDROID__` blocks so it can be upstreamed.

> **Original game files are required and are never bundled.** You must own Chris Sawyer's Locomotion
> (Steam or GOG) and supply its files at runtime. Only OpenLoco's own MIT-licensed `data/` and the
> OpenGraphics `objects` pack are shipped in the APK.

## Status

| Phase | State |
|---|---|
| 0. Native macOS baseline build | ✅ Builds (arm64, vcpkg static), 43/43 unit tests pass, runs with Steam game data to the main menu. |
| 1. Android toolchain & dependencies | ✅ All deps build via vcpkg (arm64-android, API 24, static libc++); `libmain.so` links (≈11 MB stripped) exporting `SDL_main` + SDL JNI. Not yet run on a device. |
| 2. Android app shell (Gradle) | ⏳ Not started |
| 3. Game data import (SAF) | ⏳ Not started |
| 4. Touch controls & UI | ⏳ Not started |
| 5. On-device testing | ⏳ Not started |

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

OpenLoco asks for the folder on first launch, or set it in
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

## TODO

- [x] Run the macOS build with real game data to the main menu
- [x] Phase 1: libmain.so for arm64-v8a
- [ ] Phase 2 onwards
