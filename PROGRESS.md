# PocketLTE OS progress

2026-12-19 · K132-Adv only · development · public release held

| Order | Work item | State | Evidence needed |
|---|---|---|---|
| M0 | Pin upstream and build unmodified RX reference | In progress | SDK build, no-TX symbol check, size, separate detector run |
| M1 | Board and UI | Open | Edge input, all ten scenes, 1× snapshots, real keyboard |
| M2a | Schema and independent analysis | Open | Recover valid prefix and reproduce 18/16/832 offline |
| M2b | Local phone host | Open | Consent, QR and manual join, stop, secret rotation |
| M2c | SD recorder | Open | Durability, media faults, safe eject, replay parity |
| M3 | RX adapter and A/B | Open | Continuity, gaps, two valid windows, real bench comparison |
| M4 | Lab supervisor and paired study | Open | Fault model, independent reference and measured physical cutoff |
| M5 | Packaging | Blocked | Source audit, hardware matrix, recovery, second device and authorization |
| Later | External private LTE | Blocked | Approved compatible provider, owned phone and external infrastructure |

No physical board revision, phone, card, independent reference or qualified lab has been verified. No hardware PASS. See [test criteria](docs/verification.md).

## Host evidence · 2026-12-19

* PASS on Linux ARM64, GCC 14.2.0, Python 3.13.5. `make test` covered meter wrap, null and negative values, stale display, continuity loss, motion warning, A/B limits and the 18/20 paired fixture. Host object sizes were 504 bytes for Meter, 760 for Comparison and 60 for Pairs.
* PASS in simulation. `make detector` reported 30/30 correct and 0/10 noise false positives in 3.622 CPU seconds on this host. Seed 7, host FFT replacement. No K132-Adv timing or reception evidence.
* SDK and upstream commits are pinned. Physical check, board memory and cutoff measurements remain UNTESTED.
* CI activation is blocked. GitHub refused workflow creation for the current app. The reviewable template is in docs/ci and local tests remain runnable.
