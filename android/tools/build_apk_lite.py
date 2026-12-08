#!/usr/bin/env python3
"""Packs libmininicjas.so into a signed APK without the Android SDK.

Same output contract as android/tools/build_apk.py (NativeActivity, no Java),
but the SDK build-tools are replaced with sandbox-friendly pieces:
  - aapt2        : pypi package `aapt2` (ships a real Linux aapt2 binary)
  - android.jar  : tools/ndk-lite/android-jar/android-29.jar (AOSP mirror)
  - signing/zipalign: tools/sign-apk-py (Unlicense, pure Python; v2+v3,
    zipalign-compatible 4-byte/16 KB output)

Usage:
  python3 android/tools/build_apk_lite.py \
      --lib build/android/libmininicjas.so --out mini-ninjas.apk
"""

import argparse
import pathlib
import shutil
import subprocess
import sys
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
APK_DIR = HERE.parent / "apk"
MANIFEST = APK_DIR / "AndroidManifest.xml"
SIGN_APK_PY = REPO / "tools" / "sign-apk-py"
ANDROID_JAR = REPO / "tools" / "ndk-lite" / "android-jar" / "android-29.jar"


def find_aapt2() -> pathlib.Path:
    import aapt2  # noqa: F401  (pypi package)
    import inspect

    pkg = pathlib.Path(inspect.getfile(aapt2)).parent
    cand = pkg / "bin" / "Linux" / "aapt2"
    if not cand.is_file():
        sys.exit(f"no aapt2 binary at {cand}; pip install aapt2")
    cand.chmod(0o755)
    return cand


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lib", required=True, type=pathlib.Path, nargs="+",
                        help="built native libraries (arm64-v8a); all are packaged "
                             "under lib/arm64-v8a/ with their own file names "
                             "(the main lib plus any adrenotools hook .so files)")
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--keystore", type=pathlib.Path, default=None,
                        help="unused (kept for build_apk.py compatibility); "
                             "sign-apk-py generates a debug key when absent")
    args = parser.parse_args()

    libs: list[pathlib.Path] = args.lib
    for lib in libs:
        if not lib.is_file():
            sys.exit(f"missing library: {lib}")
    if not MANIFEST.is_file():
        sys.exit(f"missing manifest: {MANIFEST}")
    if not ANDROID_JAR.is_file():
        sys.exit(f"missing {ANDROID_JAR}")
    if not (SIGN_APK_PY / "sign_apk").is_dir():
        sys.exit(f"missing {SIGN_APK_PY}; fetch adityatelange/sign-apk-py")

    aapt2 = find_aapt2()
    work = (args.out.parent / (args.out.name + ".work")).resolve()
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)

    # 1. Link the manifest into a base APK (framework refs via android.jar).
    unsigned = work / "base.apk"
    subprocess.run([
        str(aapt2), "link", "-o", str(unsigned),
        "--manifest", str(MANIFEST), "-I", str(ANDROID_JAR),
        "--min-sdk-version", "29", "--target-sdk-version", "29",
    ], check=True)

    # 2. Add the native libraries (extractNativeLibs=true in the manifest, so
    #    deflate is fine; sign-apk-py re-aligns entries while signing). Each
    #    file keeps its own name: adrenotools looks its hooks up by name in
    #    nativeLibraryDir.
    with zipfile.ZipFile(unsigned, "a", zipfile.ZIP_DEFLATED) as zf:
        for lib in libs:
            zf.write(lib, "lib/arm64-v8a/" + lib.name)

    # 3. Sign (v2+v3, auto debug key, zipalign-compatible output).
    sys.path.insert(0, str(SIGN_APK_PY))
    from sign_apk.signer import sign_apk

    out: pathlib.Path = args.out
    out.parent.mkdir(parents=True, exist_ok=True)
    # Use the CLI entry: it generates a throwaway debug key when none is given
    # and handles alignment via sign_apk.rezip while signing.
    from sign_apk.cli import main as sign_main
    rc = sign_main(["sign", str(unsigned), str(out), "--v2", "--v3"])
    if rc != 0:
        sys.exit(f"sign-apk-py failed rc={rc}")
    print(f"signed: {out}")
    print("install with: adb install -r", out)


if __name__ == "__main__":
    main()
