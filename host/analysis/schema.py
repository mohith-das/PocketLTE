# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generate the portable JSON Schema and unit dictionary."""
import json
from pathlib import Path


def choices(words):
    return {"enum": words.split()}


def pattern(regex):
    return {"type": "string", "pattern": "^" + regex + "$"}


def obj(required, **optional):
    return dict(type="object", properties={**optional, **required},
                required=list(required), additionalProperties=False)


def nullable(rule):
    return {"anyOf": [rule, {"type": "null"}]}


uint = dict(type="integer", minimum=0, maximum=2**64-1)
pos = dict(uint, minimum=1)
number = dict(type="number", minimum=-1e12, maximum=1e12)
boolean = {"type": "boolean"}
digest = pattern("[0-9a-f]{64}")
reason = choices("complete deadline duplicate pending cancelled disconnect missing expired "
                 "reference_loss unknown clipped storage reset interlock queue overflow "
                 "changed outage insufficient moving timeout user fault shutdown imported "
                 "supervision power watchdog brownout rejected late")
base = dict(schema={"const": 1}, run_id=pattern("[A-Za-z][A-Za-z0-9_-]{0,31}"))
context = dict(**base, source=choices("sim wifi rx lab"), transport=choices("none wifi lte"),
               observer=choices("cardputer lab_server unknown"))
revision = pattern("[0-9a-f]{40}")
version = pattern("v?[0-9]+[.][0-9]+[.][0-9]+")
meta = obj(dict(**context, board={"const": "K132-Adv"}, board_alias=nullable(pattern("B[0-9]{3}")),
                firmware_tag=nullable(version), firmware_commit=nullable(revision),
                idf=nullable(version), upstream=nullable(revision), config_sha256=nullable(digest),
                protocol={"const": 1}, fixture_version=nullable(version), seed=nullable(uint),
                run_order=nullable(uint), clock=choices("monotonic synthetic unknown"),
                uncertainty_us=nullable(uint), calibration=choices("verified unverified unknown")))
segment = obj(dict(name=pattern("E[0-9]{7}[.]NDJ"), bytes=pos, sha256=digest))
end = obj(dict(**base, disposition=choices("complete stopped"), last_seq=uint,
               samples=uint, losses=uint, reason=reason, meta_sha256=digest,
               segments=dict(type="array", minItems=1, items=segment)))
units = dict(t_us="us", uncertainty_us="us", tx_bytes="byte", rx_bytes="byte",
             bytes="byte", rtt_ms="ms", deadline_ms="ms", snr_db="dB", relative_db="dB",
             age_s="s", voltage_v="V", jitter_us="us", sync_us="us", display_us="us",
             heap_bytes="byte", min_heap_bytes="byte", largest_block_bytes="byte",
             stack_min_bytes="byte", sd_bytes="byte", queue_depth="count",
             queue_peak="count", drops="count", count="count", tick_ms="ms",
             scheduled="count", duplicates="count", slot="count", unsynced_us="us",
             blocked_us="us", samples="count", losses="count")
events = []


def event(kind, status, required=None, **optional):
    fields = dict(**context, seq=uint, t_us=uint, kind={"const": kind}, status=choices(status))
    fields.update(required or {})
    optional.setdefault("reason", nullable(reason))
    optional.setdefault("valid", boolean)
    events.append(obj(fields, **optional))


event("start", "ok", scheduled=dict(pos, maximum=65535), tick_ms=pos)
event("stop", "ok stopped fault", dict(reason=reason))
event("sample", "ok missing", dict(snr_db=nullable(number), valid=boolean,
      reason=nullable(reason), slot=uint, relative_db=nullable(number), age_s=nullable(uint),
      continuity=choices("same changed unknown"), motion=choices("still moving unknown")),
      window=choices("A B move settle_a settle_b none"))
event("app_test", "ok timeout late pending miss", dict(trial_id=pos, tx_bytes=uint,
      rx_bytes=uint, rtt_ms=nullable(dict(number, minimum=0)), deadline_ms=nullable(pos),
      valid=boolean, reason=nullable(reason)), duplicates=uint)
event("trial", "ok miss unknown expired", dict(trial_id=pos, direction=choices("pair tx rx"),
      accepted=nullable(boolean), reference=choices("observed unobserved unknown"),
      rx=choices("ok miss unknown"), deadline_ms=nullable(pos), valid=boolean,
      reason=nullable(reason)), duplicates=uint)
event("health", "ok degraded", **{k: nullable(number if k in ("jitter_us", "voltage_v") else uint)
      for k in list(units)[list(units).index("voltage_v"):list(units).index("count")]
      + ["unsynced_us", "blocked_us"]})
event("transition", "ok", dict(state=choices("off check ready active stopped fault window_b")))
event("fault", "fault", dict(reason=reason))
event("loss", "lost", dict(count=pos, reason=reason))
schema = {"$schema": "https://json-schema.org/draft/2020-12/schema",
          "$defs": dict(meta=meta, end=end, event={"oneOf": events}),
          "oneOf": [{"$ref": "#/$defs/"+k} for k in ("meta", "end", "event")],
          "x-units": units}
if __name__ == "__main__":
    (Path(__file__).resolve().parents[2]/"protocol/v1.schema.json").write_text(
        json.dumps(schema, indent=2)+"\n")
