# OpenLoco for Android (work in progress)

A native arm64-v8a Android port of OpenLoco: no emulation, no Wine/Box64.
Android-specific code lives in `android/` and in small `#ifdef __ANDROID__` blocks so it can be upstreamed.

> **Original game files are required and are never bundled.** You must own Chris Sawyer's Locomotion
> (Steam or GOG) and supply its files at runtime. Only OpenLoco's own MIT-licensed `data/` and the
> OpenGraphics `objects` pack are shipped in the APK.

## Status

| Phase | State |
|---|---|
| 0. Native macOS baseline build | ✅ Builds (arm64, vcpkg static), 43/43 unit tests pass, app launches to the "locate Locomotion folder" prompt. Not yet run with game data. |
| 1. Android toolchain & dependencies | ⏳ Not started |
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

## Supplying the Locomotion files

GOG offline installer (no Windows needed):

```bash
innoextract -d ~/Games/Locomotion setup_chris_sawyers_locomotion_*.exe
# The game folder is the one that contains Data/g1.DAT (innoextract may put it under app/)
```

OpenLoco then asks for that folder on first launch, or you can set `locoInstallPath` in its config.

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
- The code uses `<execution>` parallel algorithms; NDK libc++ support needs checking.

## TODO

- [ ] Run the macOS build with real game data to the main menu
- [ ] Phase 1 onwards
