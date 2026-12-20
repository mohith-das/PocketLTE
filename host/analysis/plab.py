#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Read PocketLTE v1 streams and card runs offline. No device access."""
import argparse
import csv
import hashlib
import json
import math
import platform
import re
import shutil
import sys
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent
SCHEMA = HERE/"v1.schema.json"
if not SCHEMA.exists():
    SCHEMA = HERE.parents[1]/"protocol/v1.schema.json"
SPEC = json.loads(SCHEMA.read_bytes())
DEFS = SPEC["$defs"]
EVENTS = {s["properties"]["kind"]["const"]: s for s in DEFS["event"]["oneOf"]}
CONTEXT = ("schema", "run_id", "source", "transport", "observer")


def require(condition, message="invalid field or unsupported unit"):
    if not condition:
        raise ValueError(message)


def matches(v, s):
    if "anyOf" in s:
        return any(matches(v, rule) for rule in s["anyOf"])
    if "const" in s:
        return type(v) is type(s["const"]) and v == s["const"]
    if "enum" in s:
        return v in s["enum"]
    t = s["type"]
    if t == "object":
        return (type(v) is dict and v.keys() >= set(s["required"])
                and v.keys() <= s["properties"].keys()
                and all(matches(x, s["properties"][k]) for k, x in v.items()))
    if t == "array":
        return (type(v) is list and len(v) >= s["minItems"]
                and all(matches(x, s["items"]) for x in v))
    if t == "string":
        return type(v) is str and re.fullmatch(s["pattern"], v) is not None
    if t == "null":
        return v is None
    if t == "boolean":
        return type(v) is bool
    return ((type(v) is int or (t == "number" and type(v) is float))
            and s["minimum"] <= v <= s["maximum"])


def distinct(pairs):
    require(len(dict(pairs)) == len(pairs), "duplicate JSON key")
    return dict(pairs)


def parse(raw):
    try:
        value = json.loads(raw.decode("utf8"), object_pairs_hook=distinct)
    except (ValueError, RecursionError):
        raise ValueError("invalid JSON") from None
    require(type(value) is dict)
    return value


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_object(path, name):
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 1048576,
            "missing or invalid "+name)
    raw = path.read_bytes()
    obj = parse(raw)
    require(matches(obj, DEFS[name]), "invalid "+name)
    return obj, sha(raw)


def metadata(first):
    meta = dict.fromkeys(DEFS["meta"]["required"])
    meta.update({k: first[k] for k in CONTEXT})
    meta.update(board="K132-Adv", protocol=1, clock="unknown", calibration="unknown")
    return meta


def check(e, rows, meta, ids, slots):
    k = e.get("kind")
    require(type(k) is str and k in EVENTS and matches(e, EVENTS[k]))
    require(all(e[f] == meta[f] for f in CONTEXT), "mixed run context")
    source, transport, observer = (e[f] for f in CONTEXT[2:])
    require(source == "sim" or (observer != "unknown" and transport in
            {"wifi": ["wifi"], "rx": ["none", "lte"], "lab": ["lte"]}[source]),
            "source/transport mismatch")
    require((not rows) == (k == "start") and
            (not rows or rows[-1]["kind"] != "stop"), "invalid run boundary")
    if k == "start" and "scheduled" in e:
        require(source in ("sim", "lab"))
    if k == "stop":
        require((e["reason"] == "complete") == (e["status"] == "ok"), "stop mismatch")
    expected = rows[-1]["seq"]+1 if rows else 0
    require(e["seq"] == expected + (e["count"] if k == "loss" else 0), "sequence gap or reorder")
    require(not rows or e["t_us"] >= rows[-1]["t_us"], "clock reset")
    status = e["status"]
    if k in ("app_test", "trial", "sample"):
        require(e["valid"] == (status == "ok") and
                (e["reason"] is None) == e["valid"], "inconsistent validity")
        require(not ids or k == next(iter(ids))[0], "mixed study")
        require(not slots or k == "sample", "mixed study")
    if k in ("sample", "app_test"):
        require("scheduled" not in rows[0], "mixed study")
    if k == "sample":
        require(source in ("rx", "sim") and (e["snr_db"] is not None) == e["valid"])
        require(e["slot"] == len(slots), "missing scheduled slot")
        slots.append(e["slot"])
    if k in ("app_test", "trial"):
        key = (k, e["trial_id"])
        require(key not in ids, "duplicate trial ID")
        if k == "app_test":
            require(source != "rx" and transport != "none")
            require(observer == "unknown" or
                    observer == ("cardputer" if transport == "wifi" else "lab_server"))
            rtt, deadline = e["rtt_ms"], e["deadline_ms"]
            require(deadline is not None or (source == "sim" and observer == "unknown"))
            require(status != "miss" or deadline is None)
            if status in ("ok", "late"):
                require(rtt is not None and (deadline is not None or status == "ok"))
                require(deadline is None or (rtt <= deadline) == (status == "ok"),
                        "RTT contradicts deadline")
            else:
                require(rtt is None and e["rx_bytes"] == 0)
        else:
            require(source in ("sim", "lab") and e["trial_id"] <= rows[0].get("scheduled", e["trial_id"] if observer == "unknown" else 0))
            require(source == "sim" or e["deadline_ms"] is not None)
            outcome = e["rx"] if e["reference"] == "observed" else "unknown"
            require(status == outcome or (status == "expired" and outcome == "unknown"))
        ids.add(key)


def read(path, recover=False, prototype=False):
    rows, ids, slots, segments = [], set(), [], []
    meta = None
    card = path.is_dir()
    state = "finalized" if card else "stream"
    try:
        if card:
            require(not prototype)
            meta, meta_hash = read_object(path/"META.JSN", "meta")
            files = sorted(path.glob("E*.*"))
            files = [p for p in files if p.name != "END.JSN"]
        else:
            files = [path]
        for i, p in enumerate(files, 1):
            if card:
                require(p.name in [f"E{i:07d}.NDJ", f"E{i:07d}.TMP"], "segment order")
            require(p.is_file() and not p.is_symlink(), "invalid segment")
            digest = hashlib.sha256()
            size = 0
            with p.open("rb") as stream:
                while raw := stream.readline(4097):
                    require(len(raw) <= 4096 and raw.endswith(b"\n"), "truncated or oversized line")
                    digest.update(raw)
                    size += len(raw)
                    e = parse(raw)
                    if prototype:
                        e = convert(e, rows)
                        if rows:
                            meta["transport"] = rows[0]["transport"]
                    if meta is None:
                        require(all(k in e for k in CONTEXT))
                        meta = metadata(e)
                    check(e, rows, meta, ids, slots)
                    rows.append(e)
            require(size > 0, "empty segment")
            if card:
                require(p.suffix == ".NDJ", "unfinished segment")
            segments.append(dict(name=p.name if card else "stream", bytes=size, sha256=digest.hexdigest()))
        require(rows and rows[-1]["kind"] == "stop", "missing stop")
        if card:
            end, _ = read_object(path/"END.JSN", "end")
            expected = dict(schema=1, run_id=meta["run_id"], last_seq=rows[-1]["seq"],
                            samples=len(slots), losses=sum(e.get("count", 0) for e in rows),
                            reason=rows[-1]["reason"], meta_sha256=meta_hash, segments=segments,
                            disposition="complete" if rows[-1]["reason"] == "complete" else "stopped")
            require(end == expected, "END integrity mismatch")
    except (ValueError, OSError) as err:
        issue = str(err) if isinstance(err, ValueError) else "input unavailable"
        if not recover or not rows:
            raise ValueError(f"after {len(rows)} records: {issue}") from None
        state = "partial: "+issue
    return meta, rows, state


def convert(old, rows):
    """Only the synthetic display study dialect can enter this conversion."""
    require(old.get("board") == "K132-Adv" and old.get("source") == "sim")
    k = old.get("kind")
    extra = {"start": "tool fixture tick_ms", "stop": "reason", "window_b": "",
             "sample": "snr_db status window motion", "trial": "trial_id reference rx direction",
             "app_test": "transport trial_id tx_bytes rx_bytes rtt_ms status"}
    require(type(k) is str and k in extra and old.keys() <=
            set("schema board source run_id seq t_us kind".split()+extra[k].split()))
    e = {f: old.get(f) for f in ("schema", "source", "run_id", "seq", "t_us", "kind")}
    e.update(observer="unknown", transport=rows[0]["transport"] if rows else "none", status="ok")
    if k == "start":
        e["tick_ms"] = old.get("tick_ms")
    elif k == "stop":
        e["reason"] = old.get("reason") if old.get("reason") in EVENTS["stop"]["properties"]["reason"]["enum"] else "unknown"
        if e["reason"] != "complete":
            e["status"] = "stopped"
    elif k == "window_b":
        e.update(kind="transition", state="window_b")
    elif k == "sample":
        e.update(status=old.get("status"), snr_db=old.get("snr_db"), relative_db=None,
                 age_s=None, motion=old.get("motion", "unknown"), continuity="unknown",
                 window=old.get("window", "none"), slot=next((r["slot"]+1 for r in reversed(rows) if r["kind"] == "sample"), 0))
    else:
        e.update(trial_id=old.get("trial_id"), deadline_ms=None)
        if k == "trial":
            e.update(accepted=None, direction=old.get("direction"), reference=old.get("reference"),
                     rx=old.get("rx"), status=old.get("rx"))
        else:
            require(old.get("transport") in ("WIFI", "LTE"))
            e.update(transport=old["transport"].lower(), status=old.get("status"),
                     tx_bytes=old.get("tx_bytes"), rx_bytes=old.get("rx_bytes"), rtt_ms=old.get("rtt_ms"))
            if rows and rows[0]["transport"] == "none":
                for row in rows:
                    row["transport"] = e["transport"]
    if k in ("sample", "trial", "app_test"):
        e.update(valid=e["status"] == "ok", reason=None if e["status"] == "ok" else "imported")
    return e


def ratio(n, d):
    return n/d if d else None


def stats(values):
    a = sorted(values)
    return (len(a), median(a), a[math.ceil(.95*len(a))-1]) if a else (0, None, None)


def windows(samples):
    groups = {w: [e for e in samples if e.get("window") == w] for w in ("A", "B")}
    if not any(groups.values()):
        return {}
    result = {}
    expected = ["settle_a"]*2+["A"]*15+["move"]*sum(
        e.get("window") == "move" for e in samples)+["settle_b"]*2+["B"]*15
    issue = None if [e.get("window") for e in samples] == expected else "window_order"
    gap = 0
    for e in samples:
        gap = 0 if e["valid"] else gap+1
        if e["continuity"] != "same":
            issue = e["continuity"]
        elif gap >= 3:
            issue = "outage"
    for w, group in groups.items():
        values = [e["snr_db"] for e in group if e["valid"]]
        result[w+"_n"] = len(values)
        if len(group) != 15 or len(values) < 12:
            issue = issue or "insufficient"
        result[w+"_median_db"] = median(values) if values else None
    motion = {e["motion"] for group in groups.values() for e in group}
    result.update(repeat_advised="moving" in motion, motion_unchecked="unknown" in motion,
                  comparison=issue or "descriptive",
                  B_minus_A_db=None if issue else result["B_median_db"]-result["A_median_db"])
    return result


def summary(meta, rows, state):
    out = {k: meta[k] for k in (*CONTEXT, "board", "board_alias")}
    out.update(state=state, events=len(rows), stop=rows[-1]["reason"] if rows[-1]["kind"] == "stop" else None,
               losses=sum(e.get("count", 0) for e in rows), faults=sum(e["kind"] == "fault" for e in rows),
               duplicates=sum(e.get("duplicates", 0) for e in rows))
    app, trials, samples = ([e for e in rows if e["kind"] == k] for k in ("app_test", "trial", "sample"))
    if app:
        counts = {s: sum(e["status"] == s for e in app) for s in ("ok", "late", "pending", "timeout", "miss")}
        n, med, p95 = stats([e["rtt_ms"] for e in app if e["valid"]])
        tx, rx = (sum(e[f] for e in app) for f in ("tx_bytes", "rx_bytes"))
        out.update(requests=len(app), replies=n+counts["late"], on_time=n,
                   pending=counts["pending"], late=counts["late"], timeout=counts["timeout"],
                   unspecified_miss=counts["miss"], missed_deadlines=(
                       counts["timeout"]+counts["late"] if all(e["deadline_ms"] for e in app) else None),
                   tx_bytes=tx, rx_bytes=rx, total_bytes=tx+rx, rtt_n=n, median_rtt_ms=med, p95_rtt_ms=p95)
    if trials or "scheduled" in rows[0]:
        scheduled = rows[0].get("scheduled")
        obs = [e for e in trials if e["reference"] == "observed"]
        verified = sum(e["rx"] == "ok" for e in obs)
        out.update(scheduled=scheduled, recorded=len(trials),
                   censored=scheduled-len(trials) if scheduled else None,
                   accepted=sum(e["accepted"] is True for e in trials),
                   local_unknown=sum(e["accepted"] is None for e in trials),
                   observed=len(obs), verified=verified, misses=sum(e["rx"] == "miss" for e in obs),
                   unknown_rx=sum(e["rx"] == "unknown" for e in obs),
                   unknown_reference=sum(e["reference"] == "unknown" for e in trials),
                   unobserved=sum(e["reference"] == "unobserved" for e in trials),
                   expired=sum(e["status"] == "expired" for e in trials),
                   observed_rate=ratio(len(obs), scheduled), verified_rate=ratio(verified, len(obs)))
    if samples:
        n, med, p95 = stats([e["snr_db"] for e in samples if e["valid"]])
        out.update(slots=len(samples), missing=len(samples)-n, snr_n=n, median_snr_db=med, p95_snr_db=p95)
        out.update(windows(samples))
        if "comparison" in out and (out["losses"] or state.startswith("partial") or
                                    out["stop"] != "complete" or rows[0].get("tick_ms") != 1000):
            out.update(comparison="inconclusive", B_minus_A_db=None)
    for field in ("jitter_us", "sync_us"):
        values = [abs(e[field]) for e in rows if e.get(field) is not None]
        if values:
            out[field+"_n"], out[field+"_median"], out[field+"_p95"] = stats(values)
    return out


def compare(a, b):
    require(all(a[k] == b[k] for k in ("source", "observer", "transport")), "incompatible sources")
    metrics = ("median_rtt_ms", "median_snr_db", "verified_rate", "observed_rate", "B_minus_A_db")
    common = [k for k in metrics if k in a and k in b]
    require(common, "no shared metric")
    return dict(A=a, B=b, B_minus_A={k: b[k]-a[k] if None not in (a[k], b[k]) else None for k in common})


def figure(s):
    fields = [k for k in ("requests", "replies", "on_time", "timeout", "late", "pending",
              "unspecified_miss", "scheduled", "observed", "verified", "misses", "unknown_reference",
              "unknown_rx", "censored", "slots", "snr_n", "missing", "events", "losses")
              if s.get(k) is not None]
    peak = max(s[k] for k in fields)
    title = f'{s["source"].upper()} / {s["transport"]} / {s["observer"]} — counts'
    desc = ", ".join(f"{k} {s[k]}" for k in fields)
    lines = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 820 {110+32*len(fields)}" '
             'role="img" aria-labelledby="title desc">',
             f'<title id="title">{title}</title><desc id="desc">{s["state"]}. {desc}</desc>',
             '<rect width="100%" height="100%" fill="white"/>',
             '<g fill="#07141c" font-family="sans-serif" font-size="17">',
             f'<text x="16" y="28">{title}</text><text x="16" y="56">{s["state"]}</text>']
    for i, k in enumerate(fields):
        y = 90+i*32
        lines.append(f'<text x="16" y="{y}">{k}</text><rect x="220" y="{y-15}" '
                     f'width="{380*s[k]/peak:.3f}" height="16" fill="#006858"/>'
                     f'<text x="612" y="{y}">{s[k]}</text>')
    return "\n".join(lines+["</g></svg>\n"])


def readings(rows, s):
    """One point per slot or request. Crosses indicate excluded values."""
    app = [r for r in rows if r["kind"] == "app_test"]
    data = app or [r for r in rows if r["kind"] == "sample"]
    if not data:
        return
    metric, label = ("rtt_ms", "RTT (ms)") if app else ("snr_db", "SNR (dB)")
    values = [e[metric] if e["valid"] else None for e in data]
    valid = [v for v in values if v is not None]
    lo, hi = min(valid, default=0), max(valid, default=0)
    title = f'{s["source"].upper()} / {s["transport"]} / {s["observer"]} — {label}'
    yield '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 880 390" role="img" aria-labelledby="title desc">'
    yield f'<title id="title">{title}</title><desc id="desc">{len(valid)} valid of {len(data)}. Crosses indicate exclusions. Exact records in events.jsonl.</desc>'
    yield '<rect width="100%" height="100%" fill="white"/><g fill="#07141c" font-family="sans-serif" font-size="16">'
    yield f'<text x="16" y="26">{title}</text><text x="16" y="52">{s["state"]}</text>'
    for tick in sorted({lo, hi}):
        y = 280-190*(tick-lo)/(hi-lo or 1)
        yield f'<text x="12" y="{y+5}">{tick:.5g}</text><path d="M140 {y}H846" stroke="#84939a"/>'
    for i, value in enumerate(values):
        x = 140+706*i/max(1, len(values)-1)
        if value is None:
            yield f'<path d="M{x-4} 308l8 8m0 -8l-8 8" stroke="#07141c" stroke-width="2"/>'
        else:
            y = 280-190*(value-lo)/(hi-lo or 1)
            yield f'<circle cx="{x}" cy="{y}" r="4" fill="#006858"><title>{i+1}: {value}</title></circle>'
    yield f'<text x="140" y="350">Record order 1 to {len(values)}  /  × excluded  /  {len(valid)} valid</text></g></svg>'


def plot_files(s, rows):
    yield "counts.svg", figure(s)
    trace = "\n".join(readings(rows, s))
    if trace:
        yield "readings.svg", trace+"\n"


def encode(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False)+"\n"


def bundle(path, run, origin):
    meta, rows, state = run
    s = summary(*run)
    path.mkdir()
    (path/"plots").mkdir()
    for name, content in plot_files(s, rows):
        (path/"plots"/name).write_text(content, encoding="utf8")
    (path/"events.jsonl").write_text("".join(map(encode, rows)))
    (path/"manifest.json").write_text(encode(dict(meta=meta, state=state, origin=origin,
        units=SPEC["x-units"], data_license="unspecified", analysis_license="AGPL-3.0-or-later")))
    (path/"environment.lock").write_text(encode(dict(python=platform.python_version(),
        implementation=platform.python_implementation(), dependencies=[])))
    with (path/"summary.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(s))
        writer.writeheader()
        writer.writerow(s)
    with (path/"exclusions.csv").open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["source", "seq", "trial_id", "kind", "status", "reason"])
        for e in rows:
            if e.get("valid") is False or e["kind"] in ("fault", "loss") or e["status"] != "ok":
                writer.writerow([meta["source"], e["seq"], e.get("trial_id"), e["kind"], e["status"], e.get("reason")])
        if s.get("censored"):
            seen = {e.get("trial_id") for e in rows}
            for i in range(1, s["scheduled"]+1):
                if i not in seen:
                    writer.writerow([meta["source"], None, i, "trial", "censored", "no_record"])
        if state.startswith("partial"):
            writer.writerow([meta["source"], None, None, "run", "partial", state])
    shutil.copyfile(__file__, path/"plab.py")
    shutil.copyfile(SCHEMA, path/"v1.schema.json")
    license_path = HERE/"LICENSE"
    shutil.copyfile(license_path if license_path.exists() else HERE.parents[1]/"LICENSE", path/"LICENSE")
    (path/"REBUILD.txt").write_text("From this folder with the Python in environment.lock run\n"
                                    "python3 plab.py replot . rebuilt\n"
                                    "diff -r plots rebuilt\n")
    sums = "".join(f"{sha(p.read_bytes())}  {p.relative_to(path)}\n" for p in sorted(path.rglob("*")) if p.is_file())
    (path/"SHA256SUMS").write_text(sums)
    return s


def replot(path, output):
    manifest = parse((path/"manifest.json").read_bytes())
    state = manifest["state"]
    require(state in ("stream", "finalized") or re.fullmatch(r"partial: [a-zA-Z /]+", state))
    meta, rows, _ = read(path/"events.jsonl", recover=state.startswith("partial"))
    require(len(rows) == len((path/"events.jsonl").read_bytes().splitlines()))
    require(matches(manifest["meta"], DEFS["meta"]) and all(
        manifest["meta"][k] == meta[k] for k in CONTEXT))
    s = summary(manifest["meta"], rows, state)
    output.mkdir()
    for name, content in plot_files(s, rows):
        (output/name).write_text(content, encoding="utf8")
    return s


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="cmd", required=True)
    for name in ("validate", "summarize", "compare", "bundle", "recover", "import-html", "replot"):
        sub = commands.add_parser(name)
        sub.add_argument("input", type=Path)
        if name not in ("validate", "summarize"):
            sub.add_argument("other" if name == "compare" else "output", type=Path)
    a = parser.parse_args()
    if a.cmd == "replot":
        return replot(a.input, a.output)
    run = read(a.input, recover=a.cmd == "recover", prototype=a.cmd == "import-html")
    if a.cmd == "validate":
        return dict(state=run[2], events=len(run[1]), source=run[0]["source"])
    if a.cmd == "summarize":
        return summary(*run)
    if a.cmd == "compare":
        return compare(summary(*run), summary(*read(a.other)))
    require(not a.input.is_dir() or a.input.resolve() not in a.output.resolve().parents,
            "choose output outside original")
    return bundle(a.output, run, a.cmd)


if __name__ == "__main__":
    try:
        print(encode(main()), end="")
    except ValueError as exc:
        sys.exit("Rejected: "+str(exc))
    except (OSError, TypeError, KeyError, RecursionError):
        sys.exit("Invalid input or unavailable output. Use a new destination.")
