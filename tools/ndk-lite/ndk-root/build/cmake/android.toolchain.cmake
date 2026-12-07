# Poor-man's Android NDK toolchain (sandbox): drives zig cc against the
# vendored sysroot headers and stub libraries. Mirrors the subset of the
# official NDK build/cmake/android.toolchain.cmake contract that
# scripts/build-android.sh relies on (ANDROID_ABI, ANDROID_PLATFORM,
# CMAKE_SYSTEM_NAME=Android so that if(ANDROID) branches fire).
# Local sandbox toolchain helper; a real NDK provides its own file here.

set(CMAKE_SYSTEM_NAME Android)
set(CMAKE_SYSTEM_VERSION 29)

get_filename_component(_ndk_lite_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(ANDROID_NDK "${_ndk_lite_root}" CACHE PATH "ndk-lite root")
set(CMAKE_ANDROID_NDK "${_ndk_lite_root}")
set(CMAKE_SYSROOT "${_ndk_lite_root}/toolchains/llvm/prebuilt/linux-x86_64/sysroot")

if(NOT ANDROID_ABI)
  set(ANDROID_ABI "arm64-v8a")
endif()
set(CMAKE_ANDROID_ARCH_ABI "${ANDROID_ABI}")
if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(CMAKE_SYSTEM_PROCESSOR aarch64)
  set(CMAKE_ANDROID_ARCH arm64)
else()
  message(FATAL_ERROR "ndk-lite supports ANDROID_ABI=arm64-v8a only (got ${ANDROID_ABI})")
endif()

if(NOT ANDROID_PLATFORM)
  set(ANDROID_PLATFORM "android-29")
endif()
string(REGEX REPLACE "android-" "" _api "${ANDROID_PLATFORM}")
set(CMAKE_SYSTEM_VERSION "${_api}")
set(ANDROID_PLATFORM_LEVEL "${_api}")

set(_prebuilt "${_ndk_lite_root}/toolchains/llvm/prebuilt/linux-x86_64")
set(CMAKE_C_COMPILER "${_prebuilt}/bin/aarch64-linux-android29-clang")
set(CMAKE_CXX_COMPILER "${_prebuilt}/bin/aarch64-linux-android29-clang++")
set(CMAKE_AR "${_prebuilt}/bin/llvm-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${_prebuilt}/bin/llvm-ranlib" CACHE FILEPATH "")
set(CMAKE_STRIP "${_prebuilt}/bin/llvm-strip" CACHE FILEPATH "")
set(CMAKE_LINKER "${_prebuilt}/bin/aarch64-linux-android29-clang++" CACHE FILEPATH "")

# Cross-compiling: do not run binaries, do not search the host.
set(CMAKE_CROSSCOMPILING TRUE)

set(CMAKE_C_COMPILER_WORKS TRUE CACHE INTERNAL "")
set(CMAKE_CXX_COMPILER_WORKS TRUE CACHE INTERNAL "")
set(CMAKE_SIZEOF_VOID_P 8)
set(CMAKE_HAVE_LIBC_PTHREAD TRUE)
set(CMAKE_HAVE_PTHREAD_CREATE TRUE)
set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# The NDK's own toolchain sets these; our libc++ is static (no STL variants).
set(ANDROID_STL "c++_static")
set(CMAKE_CXX_STANDARD_LIBRARIES "")
set(ANDROID_TOOLCHAIN clang)
