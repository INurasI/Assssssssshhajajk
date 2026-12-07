#!/usr/bin/env bash
# Builds the patched host codegen tool (sdk/out/linux-amd64/rexglue).
# Adapted from mini-ninjas-nx scripts/build-host.sh (GPL-3.0),
# https://github.com/infriker/mini-ninjas-nx @ 7c83f0017fd16d79a1ef347b2d08d9243f8bddc9
# Differences: any host compiler works (CC/CXX override; zig wrappers under
# tools/zigbin are used when no clang is installed), no -march pinning.
set -euo pipefail
cd "$(dirname "$0")/.."
test -d sdk/thirdparty || { echo 'Run scripts/prepare-sdk.sh first' >&2; exit 1; }

CC="${CC:-}"
CXX="${CXX:-}"
if [ -z "$CC" ]; then
  if command -v clang >/dev/null 2>&1; then CC=clang; CXX=clang++;
  elif command -v gcc >/dev/null 2>&1; then CC=gcc; CXX=g++;
  else CC="$PWD/tools/zigbin/cc"; CXX="$PWD/tools/zigbin/c++"; fi
fi

# Hosts without pkg-config (or without X11/Wayland dev packages) get the
# bundled stand-in so the configure-time checks in src/ui can pass; the
# rexglue codegen target does not link rexui.
if ! command -v pkg-config >/dev/null 2>&1 && [ -x tools/pkgconf-fake/pkg-config ]; then
  PATH="$PWD/tools/pkgconf-fake:$PATH"; export PATH
fi

cmake -S sdk -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_TRACY=OFF \
  -DREXGLUE_ENABLE_PERF_COUNTERS=OFF -DSDL_UNIX_CONSOLE_BUILD=ON \
  -DSDL_X11_XSCRNSAVER=OFF -DSDL_X11_XTEST=OFF -DSDL_WAYLAND_LIBDECOR=OFF \
  -DREXGLUE_SDL_DESKTOP_BACKENDS=OFF \
  -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBTHAI=OFF -DSDL_FRIBIDI=OFF \
  -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_OSS=OFF -DSDL_LIBUDEV=OFF \
  -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_ALSA=OFF \
  -DSDL_KMSDRM=OFF -DSDL_RPI=OFF -DSDL_VIVANTE=OFF -DSDL_ROCKCHIP=OFF \
  -DSDL_HIDAPI=OFF -DSDL_HIDAPI_JOYSTICK=OFF -DSDL_HIDAPI_LIBUSB=OFF \
  -DSDL_LIBURING=OFF -DSDL_GPU_OPENXR=OFF -DSDL_OPENVR=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-L$PWD/tools/host-shim/lib" \
  -DCMAKE_SHARED_LINKER_FLAGS="-L$PWD/tools/host-shim/lib" \
  -DREXGLUE_STATIC_LINKAGE=ON \
  ${REXGLUE_HOST_SDL_FLAGS:-}
cmake --build build/host --target rexglue -j "${JOBS:-4}"
sdk/out/linux-amd64/rexglue --version
