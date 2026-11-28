<div align="center">

# Locomotion for Android

### Play Chris Sawyer's Locomotion natively on Android phones and tablets: an unofficial Android port of OpenLoco

[![Platform](https://img.shields.io/badge/platform-Android%207.0%2B-3DDC84?logo=android&logoColor=white)](#requirements)
[![ABI](https://img.shields.io/badge/ABI-arm64--v8a-blue)](#requirements)
[![Engine](https://img.shields.io/badge/engine-OpenLoco%20v26.09-orange)](https://github.com/OpenLoco/OpenLoco)
[![SDL](https://img.shields.io/badge/SDL-3.4-lightgrey)](https://libsdl.org)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![Download APK](https://img.shields.io/github/v/release/monizb/locomotion-android?label=download%20APK&logo=android)](https://github.com/monizb/locomotion-android/releases/latest)

![Locomotion running on an Android phone: title screen](docs/screenshots/title.png)

**[⬇️ Download the APK](https://github.com/monizb/locomotion-android/releases/latest)** ·
[🌐 Website](https://monizb.github.io/locomotion-android/) ·
[How to install](#install-the-apk) ·
[Get the game files](#get-the-original-game-files) ·
[Touch controls](#touch-controls) ·
[FAQ](#faq) ·
[Build from source](#build-from-source)

</div>

---

**Locomotion for Android** brings the classic 2004 transport tycoon game *Chris Sawyer's Locomotion*
to Android as a **native arm64 app**: no emulator, no Wine, no Box64, no streaming. It is built on
[**OpenLoco**](https://github.com/OpenLoco/OpenLoco), the open-source C++ re-implementation of
Locomotion, compiled for Android with full **touch controls**, **pinch-to-zoom**, a **phone-sized
UI** and **autosave when you leave the app**.

Build railways, roads, tram lines, airports and docks; buy trains, buses, trucks, ships and aircraft;
connect towns and industries and grow your transport empire, now on your phone.

> **You need your own copy of the original game.** Like OpenLoco on PC, this app uses the graphics,
> sounds and scenarios of *Chris Sawyer's Locomotion*, which are **not included**. It's inexpensive on
> [Steam](https://store.steampowered.com/app/356430/) and
> [GOG](https://www.gog.com/game/chris_sawyers_locomotion). The app imports the files from your copy
> on first launch.

## Screenshots

| | |
|---|---|
| ![Building a railway on Android](docs/screenshots/gameplay.png) | ![Railway construction window with touch controls](docs/screenshots/construction.png) |
| *Railway and station on the Boulder Breakers scenario* | *Track construction, built entirely by touch* |
| ![Build Trains window on a phone](docs/screenshots/build-trains.png) | ![Scenario selection](docs/screenshots/scenarios.png) |
| *Buying a locomotive and carriages* | *All original scenarios* |
| ![First launch: import your Locomotion files](docs/screenshots/import.png) | ![Loading a saved game](docs/screenshots/load-game.png) |
| *First launch: pick your Locomotion folder* | *Save and load games* |

## Features

- ✅ **Native Android (arm64-v8a)**: the real OpenLoco engine compiled with the Android NDK, running
  at the game's full 40 updates per second.
- ✅ **Touch controls** designed for the game: tap, long-press for right-click, drag to scroll the
  map, **smooth pinch-to-zoom**, two-finger pan, drag-and-drop in lists.
- ✅ **Phone-sized interface**: the UI scales automatically to your screen density, toolbars stay
  clear of **rounded screen corners**, and small buttons have enlarged touch targets.
- ✅ **Android back button**: closes windows, cancels tools, then offers to return to the title.
- ✅ **On-screen keyboard** pops up for company names, save names and search boxes.
- ✅ **Autosave when you switch apps**, so Android killing the app in the background won't lose progress.
- ✅ **Easy setup**: a first-launch screen imports the original game files from any folder using
  Android's file picker.
- ✅ **Full screen**, landscape, screen kept awake while you play.
- ✅ Bluetooth **mouse, keyboard and gamepad** still work.
- ✅ Everything from OpenLoco v26.09: bug fixes, larger maps, cheats menu, new options and more.

## Requirements

| | |
|---|---|
| Android version | **Android 7.0 (API 24) or newer** (tested on Android 17) |
| CPU | **64-bit ARM (arm64-v8a)**: practically every phone and tablet from the last ~8 years |
| Storage | ~35 MB for the app + ~510 MB for your imported game files |
| Game files | Your own copy of **Chris Sawyer's Locomotion** (Steam or GOG) |

Tested on a Motorola edge 60 pro (Android 17, 2712×1220): steady 40 fps, 33–41 fps while panning
the map, about one CPU core.

## Install the APK

1. On your phone, open the **[latest release](https://github.com/monizb/locomotion-android/releases/latest)**
   and download `locomotion-android-<version>.apk`.
2. Open the downloaded file. If Android asks, allow your browser or file manager to
   **install unknown apps** (Settings → Apps → Special app access → Install unknown apps).
3. Tap **Install**. Google Play Protect may warn that the app is from an unknown developer; tap
   *More details → Install anyway*. The APK is built from the source in this repository.
4. Open **OpenLoco** from your app drawer and follow the import screen (next section).

To check your download, compare its SHA-256 checksum with the one in the release notes. Releases are
signed with this certificate (SHA-256):
`56:84:7D:93:6B:CF:AE:37:F4:9D:F7:D6:CA:CE:9D:76:F9:FF:F0:8B:B2:87:54:E6:54:8D:7F:4B:28:DB:DF:72`

## Get the original game files

You need the folder of an installed copy of Locomotion, the one that contains `Data`, `ObjData` and
`Scenarios` (with `Data/g1.DAT` inside). Pick whichever matches your copy:

<details>
<summary><b>Steam on Windows</b></summary>

Install Chris Sawyer's Locomotion from your Steam library. The folder is usually
`C:\Program Files (x86)\Steam\steamapps\common\Locomotion`.
</details>

<details>
<summary><b>Steam on macOS or Linux</b> (the game is Windows-only, so download it with SteamCMD)</summary>

```bash
# macOS: Valve's official SteamCMD
mkdir -p ~/steamcmd && curl -fsSL https://steamcdn-a.akamaihd.net/client/installer/steamcmd_osx.tar.gz | tar zxf - -C ~/steamcmd
~/steamcmd/steamcmd.sh +@sSteamCmdForcePlatformType windows +force_install_dir ~/Games/Locomotion \
  +login YOUR_STEAM_USERNAME +app_update 356430 validate +quit
```

Type your Steam password and Steam Guard code when asked. If SteamCMD aborts right after updating
itself, run the command again. On Linux use `steamcmd_linux.tar.gz` and `steamcmd.sh` the same way.
</details>

<details>
<summary><b>GOG</b></summary>

On Windows, run the installer; the folder is usually `C:\GOG Games\Chris Sawyer's Locomotion`.
On macOS or Linux, unpack the offline installer without running it:

```bash
brew install innoextract   # or: sudo apt install innoextract
innoextract -d ~/Games/Locomotion setup_chris_sawyers_locomotion_*.exe
```
</details>

Then **copy the game folder to your phone**, for example into its `Download` folder over USB.
Only `Data`, `ObjData` and `Scenarios` are needed (about 510 MB).

## First launch: import the game files

1. Open **OpenLoco**. Without game files you'll see *"Original game files required"*.
2. Tap **Select Locomotion folder** and pick the folder you copied (the one containing `Data`).
   Picking its parent folder also works.
3. The app copies the files into its own storage (about 20 seconds) and starts the game. You can
   delete the copy in `Download` afterwards.

<details>
<summary>Developer shortcut: push the files with adb</summary>

```bash
D=/sdcard/Android/data/io.openloco.android/files/locomotion
adb shell mkdir -p $D
for d in Data ObjData Scenarios; do adb push "/path/to/Locomotion/$d" $D/; done
adb shell chmod -R o+rX $D   # release builds can't read files owned by the adb shell otherwise
```
</details>

## Touch controls

| Where | Gesture | Does |
|---|---|---|
| Buttons, tabs, title bars | tap / drag | click / move windows |
| Map | **tap** | select, build, place (left click) |
| Map | **long-press** (0.4 s, with a buzz) | right click: cancel, remove, context actions |
| Map | **drag with one finger** | scroll the map (with a build tool active: drag the tool) |
| Anywhere | **pinch** | smooth zoom in and out |
| Anywhere | two-finger drag / two-finger tap | scroll / right click |
| Lists | drag up/down / drag sideways | scroll / drag and drop (e.g. a wagon onto the sell button) |
| Back button | | close the top window, cancel the current tool, or return to the title |

The UI size can be changed in **Options → Display → Scale**.

## FAQ

<details>
<summary><b>Is this the official OpenLoco or Locomotion app?</b></summary>

No. This is an **unofficial, fan-made Android port**. It is not affiliated with or endorsed by
Chris Sawyer, Atari, or the OpenLoco developers. All credit for the engine goes to the
[OpenLoco contributors](https://github.com/OpenLoco/OpenLoco/blob/master/CONTRIBUTORS.md); this
repository adds the Android build, app and touch controls.
</details>

<details>
<summary><b>Is it free? Does it include the game?</b></summary>

The app is free and open source (MIT). It does **not** include Locomotion's graphics, sounds,
music or scenarios; you need your own copy of the original game from Steam or GOG. Please don't ask
for, or share, the game files.
</details>

<details>
<summary><b>Can I continue my PC saves?</b></summary>

Yes. Locomotion and OpenLoco `.SV5` saves load as usual. Put them in
`Android/data/io.openloco.android/files/save/` on the phone (e.g. with `adb push` or a file manager
that can access that folder) and use **Load Game**.
</details>

<details>
<summary><b>Is it on Google Play? iPhone?</b></summary>

Not at the moment: Android only, installed from the APK in
[Releases](https://github.com/monizb/locomotion-android/releases). There is no iOS version.
</details>

<details>
<summary><b>My phone is 32-bit / x86, will it work?</b></summary>

Only 64-bit ARM (arm64-v8a) builds are published for now, which covers almost all current devices.
x86_64 (for emulators and Chromebooks) is on the roadmap.
</details>

<details>
<summary><b>Something doesn't work</b></summary>

Please [open an issue](https://github.com/monizb/locomotion-android/issues) with your phone model,
Android version and what you did. A log helps a lot:
`adb logcat -s OpenLoco SDL SDL/APP SDL/ERROR AndroidRuntime`.
</details>

## Known issues

- Large windows can cover most of a phone screen at the default scale; lower **Options → Scale** if
  you prefer more map space.
- Placing a vehicle on track by touch can require closing other windows first.
- The on-screen keyboard height isn't known to the game, so the focused window moves to a fixed spot
  above it.
- Saves written by the app can't be copied off the phone with `adb pull` on Android 13+; an in-app
  export is planned.

## Roadmap

- [ ] Export / import saves from the app
- [ ] x86_64 build (emulators, Chromebooks)
- [ ] Gamepad-friendly cursor
- [ ] Upstream the Android support to OpenLoco

## Build from source

Everything is in this repository: the OpenLoco engine plus the Android app in [`android/`](android/).
On macOS with the Android SDK, NDK 30 and vcpkg:

```bash
android/build.sh             # debug APK
android/build.sh --install   # build, install on a connected phone and launch
```

The full guide, covering prerequisites, how the port works, where files live on the device and all
known issues, is in **[ANDROID.md](ANDROID.md)**. The original OpenLoco README is in
[docs/OPENLOCO_README.md](docs/OPENLOCO_README.md).

## Credits and licenses

- **[OpenLoco](https://github.com/OpenLoco/OpenLoco)**: the open-source re-implementation of
  Chris Sawyer's Locomotion. MIT License.
- **[OpenGraphics](https://github.com/OpenLoco/OpenGraphics)**: free replacement objects. MIT License.
- **Android port** (`android/`, touch input and Android platform code): MIT License, same as OpenLoco.
- Bundled libraries: SDL 3 (zlib), OpenAL Soft (LGPL-2.1), libpng, zlib, yaml-cpp (MIT), {fmt} (MIT),
  sfl (zlib). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md); the full texts ship inside the app
  under `assets/licenses/`.

*Chris Sawyer's Locomotion* is a trademark of its respective owners. This project is not affiliated
with Chris Sawyer, Atari or the OpenLoco team, and contains none of the original game's assets.

---

<sub>Keywords: Chris Sawyer's Locomotion Android, Locomotion APK, OpenLoco Android, OpenLoco APK,
Locomotion mobile, transport tycoon game for Android, railway tycoon Android, train simulation
Android, native port, arm64.</sub>
