# PocketLTE offline analysis

Original reader and SIM fixtures, 2026-12-19. AGPL-3.0-or-later under the repository LICENSE. No external Python packages. Tested with CPython 3.13.5. Bench data rights are unspecified and require separate consent, privacy review and licensing. No network, device or transmit interface.

From the repository root, with a new temporary directory each time:

```sh
python3 -m unittest discover -s host/analysis -v
cli=host/analysis/plab.py
tmp=$(mktemp -d)
python3 "$cli" validate fixtures/sim/R0000001
python3 "$cli" summarize fixtures/sim/phone.jsonl
python3 "$cli" summarize fixtures/sim/pairs.jsonl
python3 "$cli" summarize fixtures/sim/windows.jsonl
python3 "$cli" compare fixtures/sim/phone.jsonl fixtures/sim/phone.jsonl
python3 "$cli" bundle fixtures/sim/phone.jsonl "$tmp/phone"
(cd "$tmp/phone" && shasum -a 256 -c SHA256SUMS && python3 -I plab.py replot . rebuilt && diff -r plots rebuilt)
```

On Linux with coreutils use `sha256sum -c SHA256SUMS` if shasum is absent. Verify checksums against a trusted copy before running any bundled code. For untrusted data use the clean checkout's reader. The lock records the exact interpreter, implementation and empty dependency set. The interpreter is not bundled. Re-run the bundle command in a new destination with the same interpreter and compare SHA256SUMS. Recreate the schema and generated examples with `python3 host/analysis/schema.py` and `python3 host/analysis/fixtures.py`. The original phone fixture is never regenerated.

## Interrupted card example

```sh
cli=host/analysis/plab.py
tmp=$(mktemp -d)
cp -R fixtures/sim/R0000001 "$tmp/broken"
mv "$tmp/broken/E0000002.NDJ" "$tmp/broken/E0000002.TMP"
printf '{"seq":' >> "$tmp/broken/E0000002.TMP"
python3 "$cli" validate "$tmp/broken"  # expected rejection
python3 "$cli" recover "$tmp/broken" "$tmp/prefix"
python3 "$cli" replot "$tmp/prefix" "$tmp/rebuilt"
diff -r "$tmp/prefix/plots" "$tmp/rebuilt"
```

With a read-only card mounted on a Mac, substitute `/Volumes/CARD/PLAB/R0000001` as input. Recover into a new folder outside the run. Valid META is required for card runs. Recovery stops at the first malformed, inconsistent or incomplete record and retains preceding validated lines in canonical JSON. No skipping, appending, repair or invented stop. A bad END or hash can leave structurally valid lines whose integrity is unknown. The whole output then remains partial. Preserve the original media separately. Do not treat an extracted events.jsonl alone as proof of finalization. Streams lack a card marker. Exit 0 from recover means output written, inspect state before use. Rejection exits nonzero.

## Interpretation

* [Format and units](../../protocol/v1.md). Validate enforces the closed schema plus ordering and semantic rules. The reader holds one run in memory. Do not use unbounded inputs. Output directories must be new.
* Phone fixture gives 18 requests, 16 matching replies, 576 + 256 = 832 application bytes. Median RTT 17 ms and nearest-rank p95 24 ms over 16 on-time pairs. Late replies contribute bytes and count as deadline misses once. Duplicate payloads, pending and unanswered requests add no reply bytes. No RF inference.
* Pairs give 20 scheduled, 20 independently observed in simulation, 18 verified, 2 misses. Verified rate divides verified by observed, including unknown RX in the denominator. Unknown reference, unobserved and unrecorded scheduled trials are distinct. Unrecorded means censored, including possible data loss. Undefined statistics are null in JSON and blank in CSV. Exclusions list non-ok events and censored IDs for review, without removing them from failure counts.
* Window statistics require at least 12 usable ticks in each 15-slot window, no three consecutive gaps and verified continuity including movement. Signed B minus A is descriptive. Example −2 to 4 dB gives +6 dB. The overall sample median includes unscored ticks. Jitter uses absolute magnitude. The analysis assumes the recorder emitted scheduled slots correctly. No clock alignment or physical calibration is inferred.
* Compare reports separate summaries and B minus A for shared metrics, rejecting mismatched source, observer or transport. Check study settings, deadlines, order, board and calibration before interpreting a difference. The self-comparison above is a zero-difference control. No population inference or confidence interval from one run.
* `python3 host/analysis/plab.py import-html demo.jsonl "$tmp/imported"` takes the display study's exported SIM JSONL, never HTML or executable content. Expects schema 1, K132-Adv, seq from 0, start with tick_ms and a stop. Discards tool and fixture labels. Preserves window_b as a transition. Unknown observer, continuity, local acceptance, schedule, deadlines and build metadata stay unknown. A prototype miss does not prove deadline expiry. Compatibility tested against reconstructed rows only.
* Bundles contain the canonical events, manifest, exclusions, summary, accessible SVG count chart and where applicable RTT/SNR trace, environment lock, script, schema, license, rebuild command and SHA256SUMS. Raw recorder files stay separate. Keep SIM and bench packages separate. Never publish an unchecked bundle.
