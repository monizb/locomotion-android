#!/usr/bin/env bash
# Build the OpenLoco debug APK.
#
# Usage: android/build.sh [--install]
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

./gradlew assembleDebug

APK="$PWD/app/build/outputs/apk/debug/app-debug.apk"
echo "APK: $APK ($(du -h "$APK" | cut -f1))"

if [[ "${1:-}" == "--install" ]]; then
    adb install -r "$APK"
    adb shell am start -n io.openloco.android/.LauncherActivity
fi
