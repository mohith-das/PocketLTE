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
