#!/usr/bin/env bash
# Rebuilds the untracked ndk-lite layers that a workspace rewind drops:
#   sysroot symlinks, stub .so libraries, source.properties, platforms/,
#   the aaudio header supplement, and the libc++ statics (slow, --skip-libcxx
#   to omit). Idempotent: safe to re-run.
#
# Prereq: tools/ndk-lite/headers/ must exist (fornwall/ndk-headers@7334f470
# tarball extracted there) and python3 -m ziglang must be installed.
set -euo pipefail
cd "$(dirname "$0")"
SYS="$PWD/ndk-root/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
LIBDIR="$SYS/usr/lib/aarch64-linux-android/29"
mkdir -p ndk-root/platforms/android-29 "$LIBDIR" "$(dirname "$SYS/usr/include")"
ln -sfn "$PWD/headers" "$SYS/usr/include"
test -f ndk-root/source.properties || \
  printf 'Pkg.Desc = Android NDK\nPkg.Revision = 27.3.13750724\n' > ndk-root/source.properties

# Stub shared libraries: link-time only, the device supplies the real ones.
printf 'int __linkstub;\n' > /tmp/ndk_lite_stub.c
for L in c m dl log android aaudio z vulkan GLESv2 EGL OpenSLES pthread atomic; do
  test -f "$LIBDIR/lib$L.so" && continue
  python3 -m ziglang cc -target aarch64-linux-android --sysroot="$SYS" -nostdlib \
    -shared -fPIC /tmp/ndk_lite_stub.c -o "$LIBDIR/lib$L.so" -Wl,-soname,lib$L.so
done

# aaudio header supplement: the vendored snapshot predates API-28 types that
# SDL3 references. Values match the official NDK AAudio.h enum assignments
# (MediaRecorder/AudioAttributes-compatible).
grep -q "ndk-lite supplement" headers/aaudio/AAudio.h || cat >> headers/aaudio/AAudio.h << 'EOF'

/* ---- ndk-lite supplement: declarations from newer NDK AAudio.h (values from
   the official NDK header; enums match MediaRecorder/AudioAttributes). ---- */
enum {
    AAUDIO_INPUT_PRESET_GENERIC = 1,
    AAUDIO_INPUT_PRESET_CAMCORDER = 5,
    AAUDIO_INPUT_PRESET_VOICE_RECOGNITION = 6,
    AAUDIO_INPUT_PRESET_VOICE_COMMUNICATION = 7,
    AAUDIO_INPUT_PRESET_UNPROCESSED = 9,
    AAUDIO_INPUT_PRESET_VOICE_PERFORMANCE = 10,
    AAUDIO_INPUT_PRESET_SYSTEM_HOTWORD = 1999,
};
typedef int32_t aaudio_input_preset_t;

enum {
    AAUDIO_CONTENT_TYPE_UNKNOWN = 0,
    AAUDIO_CONTENT_TYPE_SPEECH = 1,
    AAUDIO_CONTENT_TYPE_MUSIC = 2,
    AAUDIO_CONTENT_TYPE_MOVIE = 3,
    AAUDIO_CONTENT_TYPE_SONIFICATION = 4,
};
typedef int32_t aaudio_content_type_t;

enum {
    AAUDIO_SESSION_ID_ALLOCATE = 0,
    AAUDIO_SESSION_ID_NONE = -1,
};
typedef int32_t aaudio_session_id_t;

enum {
    AAUDIO_ALLOW_CAPTURE_BY_ALL = 1,
    AAUDIO_ALLOW_CAPTURE_BY_SYSTEM = 2,
    AAUDIO_ALLOW_CAPTURE_BY_NONE = 3,
};
typedef int32_t aaudio_allowed_capture_policy_t;
/* ---- end ndk-lite supplement ---- */
EOF

if [ "${1:-}" != "--skip-libcxx" ]; then
  bash ./build-libcxx.sh
  # Drop the three objects that duplicate libc++abi symbols.
  for obj in cxx_exception.o cxx_new_handler.o cxx_typeinfo.o; do
    python3 -m ziglang ar d out/aarch64-android/lib/libcxx.a "$obj" 2>/dev/null || true
  done
fi
for a in libcxx.a libcxxabi.a libunwind.a; do
  ln -sfn "$PWD/out/aarch64-android/lib/$a" "$LIBDIR/$a"
done
echo "ndk-lite sysroot layers ready."
