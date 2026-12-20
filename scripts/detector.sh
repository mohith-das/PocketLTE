#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
repo=${NOMODEM:-../pocketlte-upstream}
rev=$(python3 -c 'import json;print(json.load(open("dependencies.lock.json"))["nomodem"])')
test "$(git -C "$repo" rev-parse HEAD)" = "$rev"
git -C "$repo" diff --exit-code HEAD -- apps/cell_scan
src="$repo/apps/cell_scan/main"
mkdir -p build
"${CC:-cc}" -std=gnu11 -O2 -I"$src" tests/detector.c "$src/pss.c" "$src/sss.c" "$src/synth.c" -lm -o build/detector
./build/detector
