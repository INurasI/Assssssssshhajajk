#!/usr/bin/env bash
# Builds the Android host library (libminininjas.so) with the Android NDK.
# Requires: Android SDK + NDK r26+, CMake >= 3.22, Ninja, a JDK (for APK steps),
# and a prepared sdk/ (scripts/prepare-sdk.sh) plus generated-perf/
# (scripts/build-host.sh && scripts/generate.sh).
#
# Usage:
#   scripts/build-android.sh [arm64-v8a] [android-29]
# Env:
#   ANDROID_NDK  - NDK root (default: $ANDROID_HOME/ndk/<latest>)
#   BUILD_DIR    - build directory (default: build/android)
set -euo pipefail
cd "$(dirname "$0")/.."

ABI="${1:-arm64-v8a}"
API="${2:-android-29}"

if [ -z "${ANDROID_NDK:-}" ]; then
  if [ -n "${ANDROID_HOME:-}" ]; then
    ANDROID_NDK="$(ls -d "$ANDROID_HOME"/ndk/* 2>/dev/null | sort -V | tail -1 || true)"
  fi
fi
test -n "${ANDROID_NDK:-}" && test -f "$ANDROID_NDK/build/cmake/android.toolchain.cmake" || {
  echo 'Set ANDROID_NDK to an Android NDK root (or ANDROID_HOME with ndk/ installed)' >&2; exit 1; }

test -d sdk || { echo 'sdk/ missing: run scripts/prepare-sdk.sh first' >&2; exit 1; }
test -e generated-perf/sources.cmake || { echo 'generated-perf/ missing: run scripts/build-host.sh && scripts/generate.sh first' >&2; exit 1; }

BUILD_DIR="${BUILD_DIR:-build/android}"
cmake -G Ninja -S . -B "$BUILD_DIR" \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI="$ABI" \
  -DANDROID_PLATFORM="$API" \
  -DCMAKE_BUILD_TYPE=Release \
  -DMINININJAS_TARGET=android \
  -DREXGLUE_ENABLE_TRACY=OFF
ninja -C "$BUILD_DIR" minininjas
# Adrenotools hook libraries (android-0020): built only when the vendored
# sources were copied into sdk/thirdparty (prepare-sdk.sh). Package them with
# build_apk_lite.py so they land in nativeLibraryDir. NOTE: no grep -q here —
# with pipefail its early exit SIGPIPEs ninja and fails the condition.
if ninja -C "$BUILD_DIR" -t targets all 2>/dev/null | grep "main_hook" > /dev/null; then
  ninja -C "$BUILD_DIR" main_hook file_redirect_hook gsl_alloc_hook hook_impl
  find "$BUILD_DIR" sdk/out/linux-arm64 -name "libmain_hook.so" -o -name "libfile_redirect_hook.so" \
       -o -name "libgsl_alloc_hook.so" -o -name "libhook_impl.so" 2>/dev/null | while read -r so; do
    dest="$BUILD_DIR/$(basename "$so")"
    if [ "$(readlink -f "$so")" != "$(readlink -f "$dest" 2>/dev/null || echo -)" ]; then
      cp -f "$so" "$dest"
    fi
  done
  echo "adrenotools hooks collected into $BUILD_DIR"
fi
echo "Built: $BUILD_DIR/libminininjas.so — package with android/tools/build_apk.py"
