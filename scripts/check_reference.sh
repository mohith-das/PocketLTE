#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Read-only checks on the separately built NoModem reference. No serial access.
set -eu
cd "$(dirname "$0")/.."
source_root=${NOMODEM:-../pocketlte-upstream}
ref="$source_root/apps/cell_scan"
elf="$ref/build/cell_scan.elf"
bin="$ref/build/cell_scan.bin"
nm=$(command -v xtensa-esp32s3-elf-nm)
: "${IDF_PATH:?Activate the pinned ESP-IDF environment first}"
python3 - "$source_root" "$IDF_PATH" <<'PY'
import json
import subprocess
import sys
from pathlib import Path
lock = json.loads(Path("dependencies.lock.json").read_text())
for directory, commit in zip(sys.argv[1:], (lock["nomodem"], lock["idf"]["commit"])):
    head = subprocess.check_output(["git", "-C", directory, "rev-parse", "HEAD"], text=True).strip()
    if head != commit:
        raise SystemExit("Source pin mismatch")
    print(head)
upstream = Path(sys.argv[1])
if subprocess.check_output(["git", "-C", upstream, "status", "--porcelain"]):
    raise SystemExit("Expected a clean upstream checkout")
project = json.loads((upstream / "apps/cell_scan/build/project_description.json").read_text())
if (project["project_name"], project["target"], project["git_revision"]) != (
        "cell_scan", "esp32s3", lock["idf"]["tag"]):
    raise SystemExit("Unexpected reference project, chip or SDK")
PY
# Confirm that a harmless object with a prohibited symbol name trips the original check.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
printf '%s\n' 'void esp_sdr_tx_test_marker(void) {}' |
    xtensa-esp32s3-elf-gcc -x c -c -o "$tmp/marker.o" -
if cmake -DNM="$nm" -DELF="$tmp/marker.o" -P "$ref/no_tx.cmake" >"$tmp/control.log" 2>&1; then
    echo "Unexpected acceptance of marker" >&2
    exit 1
fi
grep -q 'no_tx: transmit code linked' "$tmp/control.log"
grep -q 'esp_sdr_tx_test_marker' "$tmp/control.log"
echo 'PASS negative control rejected by upstream symbol check'
cmake -DNM="$nm" -DELF="$elf" -P "$ref/no_tx.cmake"
echo 'PASS reference ELF accepted by upstream symbol check'
xtensa-esp32s3-elf-size "$elf"
python3 - "$bin" "$elf" <<'PY'
import hashlib
from pathlib import Path
import sys
for name in sys.argv[1:]:
    data = Path(name).read_bytes()
    if not data:
        raise SystemExit("Empty output")
    print(Path(name).name, len(data), hashlib.sha256(data).hexdigest())
PY
