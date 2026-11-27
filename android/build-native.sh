#!/usr/bin/env bash
# Configure and build OpenLoco's native library (libmain.so) for Android arm64-v8a
# without Gradle. Useful for iterating on native code.
#
# Usage: android/build-native.sh [Debug|RelWithDebInfo|Release]
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_TYPE="${1:-RelWithDebInfo}"
ABI=arm64-v8a
MIN_SDK=24

: "${ANDROID_HOME:=$HOME/Library/Android/sdk}"
if [[ -z "${ANDROID_NDK_HOME:-}" ]]; then
    ANDROID_NDK_HOME="$(ls -d "$ANDROID_HOME"/ndk/* 2>/dev/null | sort -V | tail -1)"
fi
: "${VCPKG_ROOT:=$REPO_ROOT/../vcpkg}"
export ANDROID_NDK_HOME VCPKG_ROOT

[[ -f "$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" ]] || { echo "NDK not found: $ANDROID_NDK_HOME" >&2; exit 1; }
[[ -x "$VCPKG_ROOT/vcpkg" ]] || { echo "vcpkg not bootstrapped at $VCPKG_ROOT" >&2; exit 1; }

BUILD_DIR="$REPO_ROOT/build/android-$ABI-$BUILD_TYPE"

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DOPENLOCO_USE_VCPKG=ON \
    -DVCPKG_ROOT="$VCPKG_ROOT" \
    -DVCPKG_TARGET_TRIPLET=arm64-android \
    -DVCPKG_OVERLAY_TRIPLETS="$REPO_ROOT/android/cmake/triplets" \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" \
    -DANDROID_PLATFORM="android-$MIN_SDK" \
    -DANDROID_STL=c++_static \
    -DOPENLOCO_BUILD_TESTS=OFF

cmake --build "$BUILD_DIR" --target App
ls -la "$BUILD_DIR"/src/App/libmain.so
