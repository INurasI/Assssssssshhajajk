#!/usr/bin/env bash
# Generates the static recompilation of the supported Mini Ninjas executable.
# Adapted from mini-ninjas-nx scripts/generate.sh (GPL-3.0),
# https://github.com/infriker/mini-ninjas-nx @ 7c83f0017fd16d79a1ef347b2d08d9243f8bddc9
# The output (generated/, generated-perf/) is a private build artifact derived
# from the user's game copy and must never be committed or distributed.
set -euo pipefail
cd "$(dirname "$0")/.."
test -x sdk/out/linux-amd64/rexglue || { echo 'Build the patched host tool first (scripts/build-host.sh)' >&2; exit 1; }
printf '%s  %s\n' 2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6 assets/game/default.xex | sha256sum -c
test ! -e generated && test ! -e generated-perf || { echo 'Remove or move old generated outputs before regenerating' >&2; exit 1; }
mkdir -p generated
export REXGLUE_DUMP_IMAGE="$PWD/assets/default_image.bin"
sdk/out/linux-amd64/rexglue codegen minininjas.toml
python3 tools/patch_coroutines.py generated
node tools/perf/optimize_codegen.cjs generated generated-perf
echo 'Translation generated. Do not commit generated/, generated-perf/ or assets/default_image.bin.'
