# PocketLTE OS progress

2026-12-20 · K132-Adv only · development · public release held

| Order | Work item | State | Evidence needed |
|---|---|---|---|
| M0 | Pin upstream and build unmodified RX reference | In progress | SDK build, no-TX symbol check, size, separate detector run |
| M1 | Board and UI | SIM image built | Physical keys, panel, latency, full scene parity |
| M2a | Schema and independent analysis | Host PASS | Original HTML export and macOS still untested |
| M2b | Local phone host | SIM only | Consent, QR and manual join, stop, secret rotation |
| M2c | SD recorder | Host prototype | Durability, media faults, safe eject, replay parity |
| M3 | RX adapter and A/B | SIM only | Continuity, gaps, two valid windows, real bench comparison |
| M4 | Lab supervisor and paired study | Model PASS | Independent reference and measured physical cutoff |
| M5 | Packaging | Blocked | Source audit, hardware matrix, recovery, second device and authorization |
| Later | External private LTE | Blocked | Approved compatible provider, owned phone and external infrastructure |

No physical board revision, phone, card, independent reference or qualified lab has been verified. No hardware PASS. See [test criteria](docs/verification.md).

## Host evidence · 2026-12-19

* PASS on Linux ARM64, GCC 14.2.0, Python 3.13.5. `make test` covered meter wrap, null and negative values, stale display, continuity loss, motion warning, A/B limits and the 18/20 paired fixture. Host object sizes were 504 bytes for Meter, 760 for Comparison and 60 for Pairs.
* PASS in simulation. `make detector` reported 30/30 correct and 0/10 noise false positives in 3.622 CPU seconds on this host. Seed 7, host FFT replacement. No K132-Adv timing or reception evidence.
* SDK and upstream commits are pinned. Physical check, board memory and cutoff measurements remain UNTESTED.
* CI activation is blocked. GitHub refused workflow creation for the current app. The reviewable template is in docs/ci and local tests remain runnable.

## Integrated development milestone · 2026-12-19

* Merged [native Adv component](https://github.com/mohith-das/PocketLTE/commit/a41d84e9d1a0a23a77dd003667bbfcbf00da06ab) and [analysis](https://github.com/mohith-das/PocketLTE/commit/3842365bc26f532c3e3dda1bf7243ca95fd33f99). Local tests passed on the combined tree. The board suite passed undefined-behavior and bounds instrumentation. AddressSanitizer remains unverified.
* [Firmware](firmware) and [view](ui) share navigation and timed state with host tests. [12 frames](docs/preview.png) at 240 × 135 show the SIM paths. All menu items, wait, cancel, hold, three-slot stale, guided −2 to +4 dB and replay passed host checks. Controller 1,864 host bytes, RGB565 strip 5,760 bytes. Exact parity with all ten HTML scenes is unverified. Settings, file replay, on-board self-test and usable SD recording remain open.
* [Offline reader](host/analysis) passed 14 tests. C++ SIM produced all 20 phone stream records matching the JSON fixture. Four finalized host segments gave 18 requests, 16 replies, 832 bytes (18 × 32 + 16 × 16), median 17 ms, p95 24 ms. A deliberately torn second segment recovered 11 valid rows including start and stayed partial. Separate interrupted-card fixture has different boundaries. No live iPhone or physical write.
* Host detector repeat gave 30/30 and 0/10 noise false positives in 3.440 CPU seconds. No RF evidence. [Supervisor](studies/supervisor.hpp) passed 32 simulated interlock combinations, timeout, explicit stop and no restart. Mock external requests handle cancellation, lost service and expiry. Neither model is bound to hardware.
* ESP-IDF v6.1.1 with Xtensa GCC 15.2.0 accepted all five application and board translation units in syntax-only mode using the ESP32-S3 build configuration. Full link, size, upstream no-TX gate and device operation are separate checks. ROM debugging symbol setup warned about the absent ROM ELF directory.
* Next experiment after linking is a permitted, radio-off K132-Adv display and input check. Verify board revision, corners, strip boundaries, all keys, held navigation and Del recovery before card work. [Release remains held](docs/release.md).

## ESP32-S3 development build · 2026-12-20

The two earlier builds ended before linking. The resumed PocketLTE build passed for [6cf4bb4](https://github.com/mohith-das/PocketLTE/tree/6cf4bb4290da641c63311d57255da5ce4d39a987), with ESP-IDF v6.1.1 and an 8 MB K132-Adv target. This is a local SIM build, with no live Wi-Fi, SD recorder or LTE path. The separate unmodified reference still needs its own build and no-TX evidence.

| Local output | Offset | Bytes | SHA-256 |
|---|---|---:|---|
| bootloader.bin | 0x0 | 20,656 | `6a4fb742627f4344be271a2ae803d27fe55a415cd4fbecad3801e409f36b9261` |
| partition-table.bin | 0x8000 | 3,072 | `7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820` |
| pocketlte-cardputer-adv.bin | 0x10000 | 259,248 | `93007bcc0ade3c99de39ab2079e29c2bfc2b303f601e98947c3d12eb78c28e01` |

The app uses 259,248 / 1,048,576 bytes (24.72%) of the factory slot. The linker map reports 70,787 bytes of combined data/instruction RAM in use. Runtime heap, stack margins, latency and RF behavior remain unmeasured. The SDK reported a valid app checksum and validation hash. The [image check](scripts/check_image.py) passed for both image headers, appended digests, partition table and offsets. These are build-specific hashes. Build timestamps can change them.

With the pinned SDK active, run the [build commands](README.md#compile-without-flashing), then:

```sh
python scripts/check_image.py
python -m esptool --chip esp32s3 image-info firmware/build/pocketlte-cardputer-adv.bin
python -m esp_idf_size firmware/build/pocketlte-cardputer-adv.map
```

Fresh host run passed `make test`, native preview comparison and `make detector` (30/30 SIM, 0/10 noise, 3.256 CPU seconds). No hardware attached, no flash or release. Physical acceptance remains open.
