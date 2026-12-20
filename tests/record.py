# SPDX-License-Identifier: AGPL-3.0-or-later
"""Linux/macOS test writer for C++ SIM events. No device access."""
from pathlib import Path
from tempfile import TemporaryDirectory
from hashlib import sha256
import os
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host/analysis"))
import plab

def store(path, data):
    with path.open("xb") as f:
        if f.write(data) != len(data):
            raise OSError("short write")
        f.flush()
        os.fsync(f.fileno())

def run(path, rows, interrupt=False):
    path.mkdir()
    meta = plab.metadata(json.loads(rows[0]))
    meta.update(clock="synthetic", fixture_version="1.0.0")
    data = plab.encode(meta).encode()
    store(path/"META.JSN", data)
    segments = []
    for n, offset in enumerate(range(0,len(rows),6),1):
        tmp = path/f"E{n:07d}.TMP"
        blob = b"".join(rows[offset:offset+6])
        assert len(blob) <= 2048
        if interrupt and n==2:
            store(tmp, blob[:-10])
            return
        store(tmp, blob)
        dest = tmp.with_suffix(".NDJ")
        tmp.rename(dest)
        segments.append(dict(name=dest.name,bytes=len(blob),sha256=sha256(blob).hexdigest()))
    end = dict(schema=1,run_id=meta["run_id"],reason="complete",disposition="complete",
               samples=0,losses=0,last_seq=len(rows)-1,segments=segments,meta_sha256=sha256(data).hexdigest())
    store(path/"END.JSN",plab.encode(end).encode())

rows = Path("build/phone.jsonl").read_bytes().splitlines(keepends=True)
assert list(map(json.loads,rows)) == list(map(json.loads,Path("fixtures/sim/phone.jsonl").read_bytes().splitlines()))
with TemporaryDirectory() as tmp:
    card=Path(tmp)/"R0000001"
    run(card,rows)
    s=plab.summary(*plab.read(card))
    assert (s["state"],s["requests"],s["replies"],s["total_bytes"],s["median_rtt_ms"],s["p95_rtt_ms"])==("finalized",18,16,832,17,24)
    try:
        run(card,rows)
    except FileExistsError:
        pass
    else:
        raise AssertionError("reused run")
    broken=Path(tmp)/"R0000002"
    run(broken,rows,True)
    meta, prefix, state=plab.read(broken,recover=True)
    assert state.startswith("partial") and len(prefix)==11 and not (broken/"END.JSN").exists()
    print("PASS C++ SIM -> four host segments -> offline summary 18/16/832, interrupted prefix 11/20")
