# SPDX-License-Identifier: AGPL-3.0-or-later
"""Package only reviewed project sources. Never sweep a working directory."""
from io import BytesIO
from pathlib import Path
import sys
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]


def archive():
    buf = BytesIO()
    with ZipFile(buf, "w") as z:
        for name in (ROOT/"web/sources.txt").read_text().splitlines():
            path = ROOT / name
            if path.resolve() != path or not path.is_relative_to(ROOT) or not path.is_file():
                raise ValueError("Invalid source entry")
            entry = ZipInfo("PocketLTE/" + name)
            entry.external_attr = (0o100755 if name.endswith(".sh") else 0o100644) << 16
            z.writestr(entry, path.read_bytes(), compress_type=ZIP_DEFLATED)
    return buf.getvalue()


if __name__ == "__main__":
    Path(sys.argv[1]).write_bytes(archive())
