#!/usr/bin/env python3
"""Packs libminininjas.so into a debug-signed APK.

Adapted from nxnative-android dm/android/tools/build_apk.py (MIT,
Copyright 2026 seedds), https://github.com/RogelioLB/nxnative-android @
d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d

The APK has no Java code (hasCode=false): NativeActivity loads
libminininjas.so (android.app.lib_name), which provides ANativeActivity_onCreate.

Usage:
  python3 android/tools/build_apk.py \
      --lib build/android/libminininjas.so \
      --out mini-ninjas.apk \
      [--sdk "$ANDROID_HOME"] [--keystore ~/.android/minininjas-debug.jks]

Requires the Android SDK build-tools (aapt2, zipalign, apksigner) and a JDK
(keytool, apksigner's runtime). The keystore is created on first run.

License: MIT (adapted portion) / GPL-3.0-or-later (combined work).
"""

import argparse
import os
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
APK_DIR = HERE.parent / "apk"
MANIFEST = APK_DIR / "AndroidManifest.xml"
PACKAGE = "org.minininjas.android"


def find_build_tools(sdk: pathlib.Path | None) -> pathlib.Path:
    if sdk is None:
        sdk = pathlib.Path(os.environ.get("ANDROID_HOME", os.environ.get("ANDROID_SDK_ROOT", "")))
    root = sdk / "build-tools"
    if not root.is_dir():
        sys.exit(f"no build-tools under {root}; set --sdk or ANDROID_HOME")
    versions = sorted((d for d in root.iterdir() if d.is_dir()), key=lambda d: d.name)
    if not versions:
        sys.exit(f"no build-tools versions under {root}")
    return versions[-1]


def run(cmd: list[str], cwd: pathlib.Path | None = None) -> None:
    print("+", " ".join(str(c) for c in cmd))
    subprocess.run([str(c) for c in cmd], check=True, cwd=cwd)


def ensure_keystore(path: pathlib.Path) -> None:
    if path.exists():
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    run([
        "keytool", "-genkeypair", "-keystore", str(path), "-storepass", "android",
        "-keypass", "android", "-alias", "minininjas", "-keyalg", "RSA",
        "-keysize", "2048", "-validity", "10000",
        "-dname", "CN=Mini Ninjas Android (debug)",
    ])


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lib", required=True, type=pathlib.Path,
                        help="built libminininjas.so (arm64-v8a)")
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--sdk", type=pathlib.Path, default=None)
    parser.add_argument("--keystore", type=pathlib.Path,
                        default=pathlib.Path.home() / ".android" / "minininjas-debug.jks")
    args = parser.parse_args()

    lib: pathlib.Path = args.lib
    if not lib.is_file():
        sys.exit(f"missing library: {lib}")
    if not MANIFEST.is_file():
        sys.exit(f"missing manifest: {MANIFEST}")

    bt = find_build_tools(args.sdk)
    aapt2 = bt / "aapt2"
    zipalign = bt / "zipalign"
    apksigner = bt / "apksigner"

    work = (args.out.parent / (args.out.name + ".work")).resolve()
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)

    # 1. Link the manifest into a base APK. The icon comes from the system
    # (@android:drawable), so no resource table is needed.
    unsigned = (work / "base.apk").resolve()
    android_jars = (args.sdk or pathlib.Path(os.environ.get("ANDROID_HOME", "."))) / "platforms"
    android_jar = None
    if android_jars.is_dir():
        candidates = sorted(android_jars.glob("android-*/android.jar"))
        if candidates:
            android_jar = candidates[-1]
    link_cmd = [aapt2, "link", "-o", unsigned, "--manifest", MANIFEST, "-I", android_jar,
                "--min-sdk-version", "29", "--target-sdk-version", "34"]
    run(link_cmd)

    # 2. Add the native library.
    libdir = work / "lib" / "arm64-v8a"
    libdir.mkdir(parents=True)
    shutil.copy2(lib, libdir / "libminininjas.so")
    run(["zip", "-r", "-X", unsigned, "lib"], cwd=work)

    # 3. zipalign + sign.
    aligned = work / "aligned.apk"
    run([zipalign, "-f", "4", unsigned, aligned])
    ensure_keystore(args.keystore)
    run([apksigner, "sign", "--ks", args.keystore, "--ks-pass", "pass:android",
         "--key-pass", "pass:android", "--ks-key-alias", "minininjas",
         "--out", args.out, aligned])
    print(f"signed: {args.out}")
    print("install with: adb install -r", args.out)


if __name__ == "__main__":
    main()
