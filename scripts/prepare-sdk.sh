#!/usr/bin/env bash
# Prepares the pinned ReXGlue Switch/Android SDK and its submodules.
# Adapted from mini-ninjas-nx scripts/prepare-sdk.sh (GPL-3.0),
# https://github.com/infriker/mini-ninjas-nx @ 7c83f0017fd16d79a1ef347b2d08d9243f8bddc9
#
# Differences from the donor: the Switch overlay steps are optional
# (MINININJAS_TARGET=switch|android). The Android build uses the same pinned
# SDK and the same game patches: they fix game behavior (audio lifetime, XMA
# loop points, depth bias, submits), not the host GPU API.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e sdk || { echo 'sdk/ already exists; use a fresh checkout' >&2; exit 1; }
sha256sum -c patches/SHA256SUMS
git clone --no-checkout https://github.com/nx-mod/rexglue-sdk-nx.git sdk
git -C sdk checkout --detach 678f3ff20ef4229b2653410da7e8328973b2f081
for p in rexglue-nx.patch rexglue-nx-new.patch runtime-logging.patch \
         audio-client-lifetime.patch minininjas-depth-bias.patch stack-sampler.patch \
         partial-submit.patch gameplay-no-profiler.patch audio-playback.patch \
         audio-no-profiling.patch gpu-target-bandwidth.patch gpu-msaa-extents.patch; do
  git -C sdk apply --check "../patches/$p"
  git -C sdk apply "../patches/$p"
done
# Android platform overlay patches (ours) are applied in name order.
if compgen -G "patches/android-*.patch" > /dev/null; then
  for p in patches/android-*.patch; do
    git -C sdk apply --check "../$p"
    git -C sdk apply "../$p"
  done
fi
# Vendored BSD-2 dependencies that are not SDK submodules: libadrenotools
# (custom Vulkan driver loading on Android, e.g. Turnip) + its
# liblinkernsbypass. The SDK's thirdparty/CMakeLists.txt builds them only when
# this folder exists (android-0020).
if [ -d tools/libadrenotools ] && [ ! -d sdk/thirdparty/libadrenotools ]; then
  cp -r tools/libadrenotools sdk/thirdparty/libadrenotools
fi
# --headers-only: just the header dependencies a compile-check needs
# (CI runs this; the full build needs all submodules).
if [ "${1:-}" = "--headers-only" ]; then
  git -C sdk submodule update --init --depth 1 --jobs "${JOBS:-4}" \
    thirdparty/simde thirdparty/xxHash thirdparty/spdlog thirdparty/fmt \
    thirdparty/tomlplusplus thirdparty/utfcpp thirdparty/o1heap thirdparty/inja \
    thirdparty/vulkan-headers thirdparty/vulkan-memory-allocator thirdparty/spirv-headers \
    thirdparty/glslang
  echo 'Pinned SDK and header submodules ready (headers-only).'
  exit 0
fi
git -C sdk submodule update --init --depth 1 --jobs "${JOBS:-4}" \
  thirdparty/cli11 thirdparty/libmspack thirdparty/FFmpeg thirdparty/tomlplusplus \
  thirdparty/simde thirdparty/xxHash thirdparty/spdlog thirdparty/fmt thirdparty/utfcpp \
  thirdparty/imgui thirdparty/o1heap thirdparty/inja thirdparty/sdl3 \
  thirdparty/vulkan-headers thirdparty/vulkan-memory-allocator \
  thirdparty/spirv-headers thirdparty/spirv-tools thirdparty/glslang
echo 'Pinned SDK and submodules ready (target: '"${MINININJAS_TARGET:-android}"').'
