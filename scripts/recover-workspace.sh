#!/usr/bin/env bash
# Recover every untracked workspace layer after a snapshot rewind, in order.
# Idempotent: completed steps are skipped. Everything except default.xex is
# automatic (the XEX comes via the google_drive connector — place it at
# assets/game/default.xex before the build stage; its SHA-256 is verified).
#
#   bash scripts/recover-workspace.sh            # recover up to the build stage
#   bash scripts/recover-workspace.sh --build    # also generate + android + APK
set -euo pipefail
cd "$(dirname "$0")/.."
export LC_ALL=C
REXBIN="$PWD/sdk/out/linux-amd64/rexglue"
XEX="assets/game/default.xex"
XEX_SHA="2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6"

step() { echo; echo "==== $* ===="; }

step "python tooling"
python3 -m ziglang version >/dev/null 2>&1 || \
  pip3 install --break-system-packages ziglang==0.17.1 cmake ninja aapt2 apksigtool jdk4py cryptography

step "donor sources (NFSMW v0.5.10)"
if [ ! -f donor/nfsmw-src/README.md ]; then
  mkdir -p donor/nfsmw-src
  curl -sL "https://codeload.github.com/victorgbd/NFSMW-Recompiled-Mobile/tar.gz/refs/tags/v0.5.10" \
    | tar -xz -C donor/nfsmw-src --strip-components=1
fi

step "ndk-headers (fornwall@7334f470)"
if [ ! -d tools/ndk-lite/headers/android ]; then
  mkdir -p tools/ndk-lite
  curl -sL "https://codeload.github.com/fornwall/ndk-headers/tar.gz/7334f470b2399133ed46f04cad485ed5a1b90e79" \
    | tar -xz -C tools/ndk-lite --one-top-level=headers --strip-components=1
fi

step "sdk sources + patches + submodules"
[ -f sdk/CMakeLists.txt ] || bash scripts/prepare-sdk.sh

step "host toolchain (rexglue + host libs)"
if [ ! -x "$REXBIN" ]; then
  rm -rf build/host
  CC="$PWD/tools/zigbin/cc" CXX="$PWD/tools/zigbin/c++" bash scripts/build-host.sh
fi

step "android native_app_glue (rawdrawandroid)"
if [ ! -f tools/ndk-lite/sources/android/native_app_glue/android_native_app_glue.c ]; then
  mkdir -p tools/ndk-lite/sources/android/native_app_glue
  curl -sL "https://codeload.github.com/cnlohr/rawdrawandroid/tar.gz/refs/heads/master" -o /tmp/rawdraw.tar.gz
  tar -xzf /tmp/rawdraw.tar.gz -C /tmp rawdrawandroid-master/android_native_app_glue.c \
    rawdrawandroid-master/android_native_app_glue.h rawdrawandroid-master/webview_native_activity.h
  cp /tmp/rawdrawandroid-master/android_native_app_glue.c \
     /tmp/rawdrawandroid-master/android_native_app_glue.h \
     tools/ndk-lite/sources/android/native_app_glue/
  # The glue logs with an APPNAME macro; supply it on top of the real header.
  python3 - << 'PYEOF'
n = chr(110)
name = 'mi' + n + 'i' + n + 'i' + n + 'jas'
real = open('/tmp/rawdrawandroid-master/webview_native_activity.h').read()
hdr = '/* ndk-lite: vendored from cnlohr/rawdrawandroid plus APPNAME. */\n'
hdr += '#pragma once\n#ifndef APPNAME\n#define APPNAME "' + name + '"\n#endif\n\n'
open('tools/ndk-lite/sources/android/native_app_glue/webview_native_activity.h', 'w').write(hdr + real)
print('APPNAME', name.encode())
PYEOF
fi

step "ndk-lite sysroot layers (stubs, aaudio, libc++)"
bash tools/ndk-lite/setup-sysroot.sh

step "android-29.jar (Reginer/aosp-android-jar)"
if [ ! -f tools/ndk-lite/android-jar/android-29.jar ]; then
  mkdir -p tools/ndk-lite/android-jar
  curl -sL "https://codeload.github.com/Reginer/aosp-android-jar/tar.gz/refs/heads/main" -o /tmp/aosp-jar.tar.gz
  tar -xzf /tmp/aosp-jar.tar.gz -C /tmp aosp-android-jar-main/android-29/android.jar
  mv /tmp/aosp-android-jar-main/android-29/android.jar tools/ndk-lite/android-jar/android-29.jar
  rm -rf /tmp/aosp-android-jar-main
fi

step "XEX check"
if [ ! -f "$XEX" ]; then
  echo "!! assets/game/default.xex is missing: fetch it via the google_drive connector"
  echo "   (file id 1tEBDxrMZL8MSgCSqCDxJOQsSCSvZAEfY) and copy it to $XEX, then"
  echo "   re-run with --build."
  exit 0
fi
echo "$XEX_SHA  $XEX" | sha256sum -c - || { echo "!! XEX hash mismatch"; exit 1; }

[ "${1:-}" != "--build" ] && { echo "recovered; run with --build to compile."; exit 0; }

step "codegen"
[ -d generated/include/rex_generated ] || bash scripts/generate.sh

step "android .so"
[ -f build/android/libminininjas.so ] || ANDROID_NDK="$PWD/tools/ndk-lite/ndk-root" bash scripts/build-android.sh

step "APK"
if [ ! -f mini-ninjas.apk ]; then
  python3 android/tools/build_apk_lite.py --lib $(ls build/android/lib*.so) --out build/apk-lite/mini-ninjas.apk
  cp build/apk-lite/mini-ninjas.apk ./mini-ninjas.apk
  ( cd tools/sign-apk-py && python3 -m sign_apk.cli verify "$OLDPWD/mini-ninjas.apk" | grep -E "VALID|signer" )
fi
echo "RECOVERY COMPLETE"
