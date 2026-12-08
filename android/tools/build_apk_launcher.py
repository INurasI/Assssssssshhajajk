#!/usr/bin/env python3
"""Build the Mini Ninjas APK with the Java launcher (donor-port pattern).

Same output contract as android/tools/build_apk.py, plus a classes.dex with
the launcher (LauncherActivity finds the game where it lives, GameActivity
runs the game in its own :juego process). Toolchain, all sandbox-friendly:

  - javac     : OpenJDK 8 tools.jar (npm dataslope-tools-jar) on the jdk4py JRE
  - d8        : npm d8-termux (real d8.jar)
  - aapt2     : pypi package `aapt2`
  - android.jar: tools/ndk-lite/android-jar/android-30.jar
  - signing   : tools/sign-apk-py (Unlicense, pure Python; v2+v3)

Usage:
  python3 android/tools/build_apk_launcher.py \
      --lib build/android/libminininjas.so [more.so ...] --out mini-ninjas.apk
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
LAUNCHER = HERE.parent / "launcher"
SIGN_APK_PY = REPO / "tools" / "sign-apk-py"
ANDROID_JAR = REPO / "tools" / "ndk-lite" / "android-jar" / "android-30.jar"
JAVA_HOME = REPO / "tools" / "jdk4py" / "jdk4py" / "java-runtime"
JAVA = JAVA_HOME / "bin" / "java"
TOOLS_JAR = REPO / "tools" / "javac" / "tools.jar"
D8_JAR = REPO / "tools" / "javac" / "d8.jar"


def find_aapt2() -> pathlib.Path:
    import aapt2  # noqa: F401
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
                        help="built native libraries (arm64-v8a)")
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--keystore", type=pathlib.Path, default=None,
                        help="unused (sign-apk-py generates a debug key)")
    args = parser.parse_args()

    libs: list[pathlib.Path] = args.lib
    for lib in libs:
        if not lib.is_file():
            sys.exit(f"missing library: {lib}")
    for req in (MANIFEST, ANDROID_JAR, JAVA, TOOLS_JAR, D8_JAR):
        if not req.is_file():
            sys.exit(f"missing {req}")
    if not (SIGN_APK_PY / "sign_apk").is_dir():
        sys.exit(f"missing {SIGN_APK_PY}")
    JAVA.chmod(0o755)

    aapt2 = find_aapt2()
    work = (args.out.parent / (args.out.name + ".work")).resolve()
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)

    # 1. Compile res + link manifest into a base APK; --java emits R.java.
    res_zip = work / "res.zip"
    subprocess.run([str(aapt2), "compile", "--dir", str(LAUNCHER / "res"),
                    "-o", str(res_zip)], check=True)
    gen_java = work / "gen"
    unsigned = work / "base.apk"
    subprocess.run([
        str(aapt2), "link", "-o", str(unsigned),
        "--manifest", str(MANIFEST), "-I", str(ANDROID_JAR),
        "-R", str(res_zip), "--java", str(gen_java), "--auto-add-overlay",
        "--min-sdk-version", "29", "--target-sdk-version", "29",
    ], check=True)

    # 2. javac: launcher sources + R.java against android.jar (bootclasspath,
    #    like a real Android build; javac runs from tools.jar on the jdk4py JRE).
    classes = work / "classes"
    classes.mkdir()
    sources = sorted(str(p) for p in (LAUNCHER / "java").rglob("*.java"))
    sources += sorted(str(p) for p in gen_java.rglob("*.java"))
    subprocess.run([
        str(JAVA), "-cp", str(TOOLS_JAR), "com.sun.tools.javac.Main",
        "-source", "8", "-target", "8", "-encoding", "UTF-8",
        "-bootclasspath", str(ANDROID_JAR),
        "-d", str(classes), *sources,
    ], check=True)

    # 3. dx (built from AOSP platform_dalvik sources with the javac in
    #    tools.jar): class files -> classes.dex. (d8 jars are not available in
    #    a JVM-runnable form inside the sandbox; dx is pure Java and compiles.)
    dexdir = work / "dex"
    dexdir.mkdir()
    dx_classes = REPO / "tools" / "javac" / "dx-classes"
    subprocess.run([
        str(JAVA), "-cp", str(dx_classes), "com.android.dx.command.Main",
        "--dex", f"--output={dexdir / 'classes.dex'}", str(classes),
    ], check=True)

    # 4. Add classes.dex + native libraries (extractNativeLibs=true, so
    #    deflate is fine; sign-apk-py re-aligns while signing).
    with zipfile.ZipFile(unsigned, "a", zipfile.ZIP_DEFLATED) as zf:
        zf.write(dexdir / "classes.dex", "classes.dex")
        for lib in libs:
            zf.write(lib, "lib/arm64-v8a/" + lib.name)

    # 5. Sign (v2+v3, auto debug key, zipalign-compatible output).
    sys.path.insert(0, str(SIGN_APK_PY))
    from sign_apk.cli import main as sign_main

    out: pathlib.Path = args.out
    out.parent.mkdir(parents=True, exist_ok=True)
    rc = sign_main(["sign", str(unsigned), str(out), "--v2", "--v3"])
    if rc != 0:
        sys.exit(f"sign-apk-py failed rc={rc}")
    print(f"signed: {out}")
    print("install with: adb install -r", out)


if __name__ == "__main__":
    main()
