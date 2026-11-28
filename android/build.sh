#!/usr/bin/env bash
# Build the OpenLoco debug APK.
#
# Usage: android/build.sh [--release] [--install]
#   --release   build the signed release APK instead (needs ../release-signing/keystore.properties,
#               see app/build.gradle); otherwise a debug APK
#   --install   also install it on the connected device (adb install -r) and launch it
#
# Prerequisites: see ANDROID.md (JDK 17, Android SDK with NDK 30.0.16248370 + CMake 4.1.2,
# vcpkg bootstrapped at ../vcpkg or $VCPKG_ROOT).
set -euo pipefail

cd "$(dirname "$0")"

if [[ -z "${JAVA_HOME:-}" ]] && [[ -x /usr/libexec/java_home ]]; then
    JAVA_HOME="$(/usr/libexec/java_home -v 17)"
fi
export JAVA_HOME
: "${ANDROID_HOME:=$HOME/Library/Android/sdk}"
export ANDROID_HOME
[[ -f local.properties ]] || echo "sdk.dir=$ANDROID_HOME" > local.properties

RELEASE=0
INSTALL=0
for arg in "$@"; do
    case "$arg" in
        --release) RELEASE=1 ;;
        --install) INSTALL=1 ;;
        *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

if [[ $RELEASE == 1 ]]; then
    ./gradlew assembleRelease
    APK="$PWD/app/build/outputs/apk/release/app-release.apk"
    [[ -f "$APK" ]] || { echo "No signed release APK (missing signing properties?)" >&2; exit 1; }
else
    ./gradlew assembleDebug
    APK="$PWD/app/build/outputs/apk/debug/app-debug.apk"
fi
echo "APK: $APK ($(du -h "$APK" | cut -f1))"

if [[ $INSTALL == 1 ]]; then
    adb install -r "$APK"
    adb shell am start -n io.openloco.android/.LauncherActivity
fi
