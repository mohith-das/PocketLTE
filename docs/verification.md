# Acceptance matrix

Use PASS for a met criterion, FAIL for a contradiction, UNTESTED for no run and INCONCLUSIVE for insufficient observations. Record firmware commit, exact SKU and revision, tester alias, fixture, power, duration, expected and actual results, and a sanitized evidence link. Keep software fixtures and bench observations in separate folders.

| Scope | Exit test | Status |
|---|---|---|
| Host | Negative, missing, stale, held and clipped samples. Settling, 12/15 threshold and continuity. Independent reference counts. Duplicate, late and dropped replies. | Host suite PASS, see [scope](../PROGRESS.md) |
| Unmodified upstream | ESP32-S3 link, ELF size, explicit no_tx.cmake and rejected marker. | [Build PASS](../PROGRESS.md#receive-only-reference-build) |
| Synthetic detector | Seed 7 host fixture, 30/30 correct and 0/10 noise false positives. | [SIM PASS](../PROGRESS.md) |
| Physical reception | Compare a permitted passive bench observation with an independent reference on the exact Adv revision. | UNTESTED |
| Pi Linux | Native build, pseudo-terminal, shared frames, JSONL parity, HTTP echo and cancellation on loopback | [PASS](../PROGRESS.md) |
| Pi LAN | Phone on an existing trusted Wi-Fi or Ethernet subnet, verify local source access and unchanged default route | UNTESTED |
| K132-Adv UI | 56 keys, FIFO overflow, stuck interrupt, timeout, G0 recovery, native display contrast, p95 key latency below 150 ms. Test sensor on/off. | UNTESTED |
| K132-Adv storage | FAT32 absent, full, removed, read-only, delay, short write, power loss, fresh card, verified unmount. No automatic format or overwrite. | UNTESTED |
| K132-Adv phone | Record model and iOS. QR and manual join, no cellular, source retrieval, one participant, deadlines, disconnect and credential rotation. | UNTESTED |
| K132-Adv endurance | Ten cold boots and 60 minutes RX/SD/display per power source. Log heap minima, largest block, stack margins, queue peak, stalls, p95 jitter and all losses. | UNTESTED |
| K132-Adv radio | External instrument at boot, mode change, fault, replay, recovery and RX. Authorized lab review and independent cutoff before any physical trial. | UNTESTED |
| Distribution | Audit SDK blobs and source completeness, clean rebuild, flash offsets and checksums, two clean Adv installs and recovery with permission. | UNTESTED |

[Adv wiring](https://docs.m5stack.com/en/core/Cardputer-Adv) and [Adv recovery](https://docs.m5stack.com/en/guide/cardputer_adv/restore_factory). For approved recovery, switch OFF, hold G0 and attach USB data, release after power-up. Confirm the Adv factory image and port first. Avoid full erase, which can remove calibration.
