# SPDX-License-Identifier: AGPL-3.0-or-later
"""Check a locally built development image. Never connect to a device."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys


def require(ok, reason):
    if not ok:
        raise SystemExit(reason)


root = Path(__file__).resolve().parents[1]
build = root / "firmware/build"
sdk = Path(os.environ["IDF_PATH"])
lock = json.loads((root / "dependencies.lock.json").read_text())
description = json.loads((build / "project_description.json").read_text())
args = json.loads((build / "flasher_args.json").read_text())
require(description["target"] == args["extra_esptool_args"]["chip"] == lock["chip"] == "esp32s3",
        "Wrong target")
require(lock["target"] == "cardputer_adv" and lock["flash_mb"] == 8
        and args["flash_settings"]["flash_size"] == "8MB", "Wrong board or flash capacity")
require(description["git_revision"] == lock["idf"]["tag"] and
        subprocess.check_output(["git", "-C", sdk, "rev-parse", "HEAD"], text=True).strip()
        == lock["idf"]["commit"], "SDK version mismatch")
files = {"0x0": "bootloader/bootloader.bin", "0x8000": "partition_table/partition-table.bin",
         "0x10000": "pocketlte-cardputer-adv.bin"}
require(args["flash_files"] == files, "Unexpected flash layout")
sys.path.insert(0, str(sdk / "components/partition_table"))
import gen_esp32part as partitions

partitions.offset_part_table = 0x8000
partition_data = (build / files["0x8000"]).read_bytes()
table = partitions.PartitionTable.from_binary(partition_data)
require(partition_data == table.to_binary(), "Partition table digest or padding mismatch")
table.verify()
apps = [part for part in table if part.type == 0]
require(len(apps) == 1 and apps[0].subtype == 0 and apps[0].offset == 0x10000
        and apps[0].size == 1500 * 1024, "Expected one 1500 KiB factory slot")
require(all(p.offset + p.size <= 8 * 1024 * 1024 for p in table), "Partition exceeds flash")
for (offset, name), limit in zip(files.items(), (0x8000, 0x1000, apps[0].size)):
    require((build / name).is_file(), f"Missing build output {name}")
    data = (build / name).read_bytes()
    require(0 < len(data) <= limit, f"{name} does not fit")
    if offset != "0x8000":
        require(data[0] == 0xE9 and int.from_bytes(data[12:14], "little") == 9,
                f"{name} is not an ESP32-S3 image")
        require(data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:],
                f"{name} has no valid appended digest")
    print(offset, name, len(data), hashlib.sha256(data).hexdigest())
print("PASS local image layout and integrity", description["project_version"])
