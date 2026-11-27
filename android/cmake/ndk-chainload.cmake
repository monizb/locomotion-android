# Chainloaded by vcpkg's toolchain when building through Gradle.
#
# vcpkg builds its Android ports with a toolchain that reads the NDK location from the
# ANDROID_NDK_HOME environment variable. Gradle passes the NDK path as -DANDROID_NDK but
# cannot set environment variables, so export it here before vcpkg installs packages
# (vcpkg.cmake includes the chainload toolchain before running `vcpkg install`).
if (NOT DEFINED ENV{ANDROID_NDK_HOME})
    if (ANDROID_NDK)
        set(ENV{ANDROID_NDK_HOME} "${ANDROID_NDK}")
    elseif (CMAKE_ANDROID_NDK)
        set(ENV{ANDROID_NDK_HOME} "${CMAKE_ANDROID_NDK}")
    endif()
endif()

include("$ENV{ANDROID_NDK_HOME}/build/cmake/android.toolchain.cmake")
