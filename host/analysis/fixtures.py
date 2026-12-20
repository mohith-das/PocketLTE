# SPDX-License-Identifier: AGPL-3.0-or-later
"""Deterministic SIM examples. Run from a checkout to regenerate."""
from pathlib import Path
from plab import encode, metadata, sha

ROOT = Path(__file__).resolve().parents[2]/"fixtures/sim"


def stream(name, body, **start):
    rows = [dict(kind="start", **start), *body, dict(kind="stop", reason="complete")]
    return [dict(dict(schema=1, run_id="sim-"+name, seq=i, t_us=i*1000000,
                 source="sim", transport="none", observer="cardputer", status="ok"), **row)
            for i, row in enumerate(rows)]


def paired():
    return stream("pairs", [dict(kind="trial", trial_id=i, accepted=True, direction="pair",
        reference="observed", rx="miss" if i in (6, 14) else "ok",
        status="miss" if i in (6, 14) else "ok", deadline_ms=500, valid=i not in (6, 14),
        reason="deadline" if i in (6, 14) else None) for i in range(1, 21)], scheduled=20)


def signal():
    phases = ["settle_a"]*2+["A"]*15+["move"]*3+["settle_b"]*2+["B"]*15
    return stream("windows", [dict(kind="sample", slot=i, window=w, snr_db=4 if w == "B" else -2,
        relative_db=None, continuity="same", motion="moving" if w == "move" else "still",
        age_s=0, valid=True, reason=None) for i, w in enumerate(phases)], tick_ms=1000)


def card(path):
    path.mkdir(exist_ok=True)
    rows = stream("card", [dict(kind="health", jitter_us=-8, sync_us=4000, queue_peak=2,
        heap_bytes=40000, voltage_v=None), dict(kind="transition", state="stopped"),
        dict(kind="loss", count=2, status="lost", reason="queue"),
        dict(kind="fault", status="fault", reason="storage")])
    for e in rows[3:]:
        e["seq"] += 2
    rows[-1].update(status="fault", reason="storage")
    meta = metadata(rows[0])
    meta.update(clock="synthetic", seed=42, run_order=1, fixture_version="1.0.0")
    raw = encode(meta).encode()
    (path/"META.JSN").write_bytes(raw)
    segments = []
    for i, part in enumerate((rows[:3], rows[3:]), 1):
        data = "".join(map(encode, part)).encode()
        name = f"E{i:07d}.NDJ"
        (path/name).write_bytes(data)
        segments.append(dict(name=name, bytes=len(data), sha256=sha(data)))
    (path/"END.JSN").write_text(encode(dict(schema=1, run_id=meta["run_id"],
        disposition="stopped", reason="storage", last_seq=rows[-1]["seq"], losses=2,
        samples=0, meta_sha256=sha(raw), segments=segments)))


if __name__ == "__main__":
    for name, rows in [("pairs", paired()), ("windows", signal())]:
        (ROOT/(name+".jsonl")).write_text("".join(map(encode, rows)))
    card(ROOT/"R0000001")
