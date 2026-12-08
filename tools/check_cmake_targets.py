#!/usr/bin/env python3
"""Validates that every rex::* CMake target our build uses exists in the SDK.

The Android link line references the SDK's module targets (rex::runtime,
rex::gpu-xenos, ...). A typo or a renamed target only fails at configure time
on the NDK runner; this check catches it in the fast `checks` job instead.
Usage: python3 tools/check_cmake_targets.py   (from the repository root)
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def sdk_targets() -> set:
    targets = set()
    sdk = ROOT / "sdk"
    if not (sdk / "CMakeLists.txt").exists():
        print("note: sdk/ is absent (prepare-sdk.sh not run); nothing to validate")
        return targets
    for cmakelists in sdk.rglob("CMakeLists.txt"):
        text = cmakelists.read_text(encoding="utf-8", errors="replace")
        # add_library(rex::name ALIAS real) / add_library(rex::name ...)
        for m in re.finditer(r"add_library\(\s*(rex::[\w-]+)", text):
            targets.add(m.group(1))
        # ALIAS created in a loop over export names: EXPORT_NAME foo on target
        for m in re.finditer(r"EXPORT_NAME\s+([\w-]+)", text):
            targets.add("rex::" + m.group(1))
    return targets


def used_targets() -> set:
    used = set()
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8", errors="replace")
    for m in re.finditer(r"\b(rex::[\w-]+)\b", text):
        used.add(m.group(1))
    return used


def main() -> int:
    known = sdk_targets()
    used = used_targets()
    if not known:
        return 0  # sdk/ absent: validated in the CI job that prepares the SDK
    missing = sorted(used - known)
    if missing:
        for name in missing:
            print(f"::error::CMakeLists.txt: unknown SDK target {name}")
        print(f"known targets: {', '.join(sorted(known))}")
        return 1
    print(f"ok: {len(used)} rex::* target(s) resolve against the SDK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
