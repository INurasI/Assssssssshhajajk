#!/usr/bin/env bash
# Push game files to the Mini Ninjas Android port on a connected device.
#
# Usage:
#   android/tools/push_game_files.sh <local-game-dir> [--force]
#
# <local-game-dir> is your own game dump: default.xex plus the game's data
# folders (scenes, movies, data, audio, locale, ...). Nothing is downloaded —
# the port ships no game data (see docs/ANDROID.md).
#
# The package id is read bytes-exactly from android/apk/AndroidManifest.xml.
set -euo pipefail
cd "$(dirname "$0")/../.."

DUMP="${1:?usage: $0 <local-game-dir> [--force]}"
FORCE="${2:-}"
test -d "$DUMP" || { echo "not a directory: $DUMP"; exit 1; }
command -v adb >/dev/null || { echo "adb not found in PATH"; exit 1; }

PKG=$(python3 - << 'PY'
import re, glob
m = open(glob.glob('android/apk/AndroidManifest.xml')[0], 'rb').read()
print(re.search(rb'package="([^"]+)"', m).group(1).decode())
PY
)

# Find the entrypoint XEX in the dump whatever its case/extension.
XEX=$(find "$DUMP" -maxdepth 2 -iname '*.xex' | head -1)
test -n "$XEX" || { echo "no .xex found under $DUMP"; exit 1; }

# The recomp was generated from this exact image; other builds will not work.
EXPECT=2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6
GOT=$(sha256sum "$XEX" | cut -d' ' -f1)
if [ "$GOT" != "$EXPECT" ] && [ "$FORCE" != "--force" ]; then
  echo "default.xex SHA-256 mismatch:"
  echo "  got    $GOT"
  echo "  expect $EXPECT"
  echo "This port was codegen'd for the expected image (see docs/ANDROID.md)."
  echo "Pass --force to push anyway."
  exit 1
fi

DEST="/sdcard/Android/data/$PKG/files/game"
adb wait-for-device
adb shell mkdir -p "$DEST"
# Push the whole dump; if the entrypoint is not named default.xex, also push
# a copy under that name (rex_app boots "game:\\default.xex").
adb push -r "$DUMP"/. "$DEST"/
XB=$(basename "$XEX")
if [ "$XB" != "default.xex" ]; then
  adb shell "cp '$DEST/$XB' '$DEST/default.xex'"
fi
echo "pushed to $DEST"
echo "launch: adb shell am start -n $PKG/android.app.NativeActivity"
