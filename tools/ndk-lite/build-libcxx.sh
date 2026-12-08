#!/usr/bin/env bash
# Builds libc++/libc++abi/libunwind static libraries for aarch64-linux-android
# from the sources bundled with the ziglang pip package (LLVM libcxx/libcxxabi/
# libunwind), against the vendored NDK headers in ndk-root/.../sysroot.
# Feature defines mirror the set zig's own build system uses for libc++
# (extracted from the zig binary), with threads enabled for bionic.
# Local sandbox toolchain helper; the real NDK ships these prebuilt.
set -euo pipefail
cd "$(dirname "$0")"
ZIGLIB=/usr/local/lib/python3.11/dist-packages/ziglang/lib
SYS="$PWD/ndk-root/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
OUT="$PWD/out/aarch64-android"
mkdir -p "$OUT/obj" "$OUT/lib"

CXX="python3 -m ziglang c++"
TARGET="-target aarch64-linux-android --sysroot=$SYS"
NOSTDLIB="-nostdlib -nostdinc -fPIC -O2"
INC="-I $ZIGLIB/libcxx/libc -I $ZIGLIB/libcxx/src -I $ZIGLIB/libcxx -I $ZIGLIB/libcxxabi -I $ZIGLIB/libunwind -I $ZIGLIB/libcxx/include -isystem $ZIGLIB/libcxxabi/include -isystem $ZIGLIB/libunwind/include -isystem $ZIGLIB/include -isystem $SYS/usr/include/aarch64-linux-android -isystem $SYS/usr/include"
COMMON="$TARGET $NOSTDLIB $INC -include $PWD/compat.h -std=c++23 \
  -D__GTHREADS__=1 -D_LIBCPP_BUILDING_LIBRARY -D_LIBCPP_DISABLE_VISIBILITY_ANNOTATIONS \
  -D_LIBCPP_PSTL_BACKEND_SERIAL -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_NONE \
  -D_LIBCPP_HAS_THREADS=1 -D_LIBCPP_HAS_MONOTONIC_CLOCK=1 -D_LIBCPP_HAS_WIDE_CHARACTERS=1 \
  -D_LIBCPP_HAS_UNICODE=1 -D_LIBCPP_HAS_TIME_ZONE_DATABASE=1 -D_LIBCPP_HAS_TERMINAL=1 \
  -D_LIBCPP_HAS_RANDOM_DEVICE=1 -D_LIBCPP_HAS_NO_STD_MODULES -D_LIBCPP_HAS_LOCALIZATION=1 \
  -D_LIBCPP_HAS_LIBRARY_ALIGNED_ALLOCATION=0 -D_LIBCPP_HAS_FILESYSTEM=1 \
  -D_LIBCPP_ABI_NAMESPACE=__ -D_LIBCPP_ASSERTION_SEMANTIC_DEFAULT=_LIBCPP_ASSERTION_SEMANTIC_IGNORE -D_LIBCPP_ENABLE_CXX17_REMOVED_UNEXPECTED_FUNCTIONS"

build_lib() {
  local name="$1"; shift
  local defs="$1"; shift
  local srcdir="$1"; shift
  local objs=()
  echo "== $name"
  for f in "$srcdir"/*.cpp; do
    local base="$OUT/obj/${name}_$(basename "$f" .cpp)"
    objs+=("$base.o")
    if [ ! -f "$base.o" ]; then
      # shellcheck disable=SC2086
      $CXX $COMMON $defs -c "$f" -o "$base.o" 2>"$base.log" || {
        echo "FAIL $f"; tail -6 "$base.log"; return 1; }
    fi
  done
  python3 -m ziglang ar rcs "$OUT/lib/lib${name}.a" "${objs[@]}"
  echo "   -> $OUT/lib/lib${name}.a (${#objs[@]} objs)"
}

build_lib unwind "-D_LIBUNWIND_BUILDING_LIB -D_LIBUNWIND_DISABLE_VISIBILITY_ANNOTATIONS -D_LIBUNWIND_IS_NATIVE_ONLY -D_LIBUNWIND_HIDE_SYMBOLS" "$ZIGLIB/libunwind/src"
build_lib cxxabi "-D_LIBCXXABI_BUILDING_LIBRARY -DLIBCXX_BUILDING_LIBCXXABI -D_LIBCXXABI_DISABLE_VISIBILITY_ANNOTATIONS" "$ZIGLIB/libcxxabi/src"
build_lib cxx "" "$ZIGLIB/libcxx/src"
echo ALL DONE
