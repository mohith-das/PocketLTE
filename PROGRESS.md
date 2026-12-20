# PocketLTE OS progress

2026-12-20 · K132-Adv firmware and Raspberry Pi Linux · development · public release held

| Order | Work item | State | Evidence needed |
|---|---|---|---|
| M0 | Pin upstream and build unmodified RX reference | Build PASS | [Reference evidence](#receive-only-reference-build) below. Physical reception remains under M3. |
| M1 | Board and UI | SIM image built | Physical keys, panel, latency, full scene parity |
| M2a | Schema and independent analysis | Host PASS | Original HTML export and macOS still untested |
| M2b | Local HTTP test | Pi loopback and Cardputer build PASS | Manual join, physical phone, QR, WebSocket, stop and secret rotation |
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

The two earlier builds ended before linking. The resumed PocketLTE build passed for [6cf4bb4](https://github.com/mohith-das/PocketLTE/tree/6cf4bb4290da641c63311d57255da5ce4d39a987), with ESP-IDF v6.1.1 and an 8 MB K132-Adv target. This is a local SIM build, with no live Wi-Fi, SD recorder or LTE path. The separate reference build is documented below.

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

## Receive-only reference build

2026-12-20 · **M0 PASS** for the separate [NoModem cell_scan project](https://github.com/jonathanmuller/NoModem/tree/c47d28d62d4e1b0a96826e987c8fd857d81acecb/apps/cell_scan). The earlier run was interrupted at 379/748. The incremental foreground build completed the remaining 369 steps with exit code 0. The upstream checkout was clean before and after. [Pinned ESP-IDF v6.1.1](dependencies.lock.json), Xtensa GCC 15.2.0, ESP32-S3, Linux ARM64. ROM debugger symbol setup warned that ESP_ROM_ELF_DIR was unset. Debugger support remains untested.

The original [post-link check](https://github.com/jonathanmuller/NoModem/blob/c47d28d62d4e1b0a96826e987c8fd857d81acecb/apps/cell_scan/no_tx.cmake) also passed when run explicitly on the ELF. It rejected a separate inert object containing the prohibited marker name `esp_sdr_tx_test_marker`. This checks for the named SDR transmit and DAC symbols only. Physical RF output and reception remain UNTESTED. PocketLTE OS still uses simulated readings.

| Reference artifact | File bytes | SHA-256 for this build |
|---|---:|---|
| cell_scan.bin | 327,088 | `2b9116e69deb33d5d0f6f4bfc89ed55fa5af444612e9306d9141021645f6c2a6` |
| cell_scan.elf | 5,379,356 | `0280d2fb85047291a12848a7075d794f728a391b37933bb4312d15ac3488f1e1` |

The [upstream 4 MB layout](https://github.com/jonathanmuller/NoModem/blob/c47d28d62d4e1b0a96826e987c8fd857d81acecb/apps/cell_scan/partitions.csv) differs from the 8 MB PocketLTE target. The reference app uses 327,088 / 4,128,768 bytes (7.92%) of its factory partition. ESP-IDF reports 94,166 bytes of linked data/instruction RAM. Runtime heap and timing remain unknown. Esptool verified the checksum and validation hash and reported the matching ELF digest.

From PocketLTE with the pinned SDK activated and clean NoModem checkout alongside it, configure once if needed and run the [verification script](scripts/check_reference.sh). It compiles the inert marker in a temporary directory and never opens a device.

```sh
ref=../pocketlte-upstream/apps/cell_scan
idf.py -C "$ref" -DIDF_TARGET=esp32s3 reconfigure
ninja -C "$ref/build" -j4
scripts/check_reference.sh
python -m esp_idf_size "$ref/build/cell_scan.map"
python -m esptool --chip esp32s3 image-info "$ref/build/cell_scan.bin"
```

Next software experiment for M3 builds a typed, identifier-free adapter with synthetic inputs. Compare the meter and offline summaries for a known negative reading, three missing seconds and a continuity change. Pass if both show a gap, the meter clears on the third miss, and neither reports an A/B difference after a source change. No flashing, RF operation or release took place.

## Pi and shared web UI · 2026-12-20

The [second target](platforms/rpi) is a native Linux application. On the Raspberry Pi 4 Model B Rev 1.4 running Debian 13 ARM64, GCC 14.2.0 built `build/pocketlte-pi`. The router and radio settings were left unchanged. Wi-Fi (wlan0) was the default route before and after loopback testing. Ethernet was down.

* PASS on the Pi. `make -j2 test` ran the C/C++ suites, 14 analysis tests, six Pi tests and three web tests. Eight 240 × 135 frames matched the host reference byte for byte. The first stale-screen comparison exposed a different digit size. Matching the same L-key state resolved it. The interactive test used a pseudo-terminal and verified keyboard input, live clock, cancellation and terminal restoration.
* PASS on loopback. Node executed the actual page script with simulated DOM elements against a temporary HTTP listener on 127.0.0.1. The browser-side logic received 18/18 matching replies, 18 × (32 + 16) = 864 application bytes. Stop cancelled the next run. The local source ZIP matched the page. This is a different test from the deliberately lossy 18/16/832 SIM fixture.
* UNTESTED on another phone, Wi-Fi LAN, Ethernet LAN and a physical Cardputer. No network switch, flashing, live LTE, USB relay or public release. [Design, user steps and hardware acceptance](docs/decisions/004-web.md).

The initial Web UI cross-build linked at 1,043,616 bytes, leaving just 4,960 bytes in the original 1 MiB app slot. The browser preview could not connect through its proxy to the Pi's loopback address. Browser rendering and physical phone tests remain open. The test listener was closed and no LAN port was opened.

### Cardputer Web UI and Pi rebuild from embedded source · 2026-12-20

**PASS for the build and local tests.** The K132-Adv app reports version [`b7d13b0`](https://github.com/mohith-das/PocketLTE/tree/b7d13b0ef36f3f32f126ee64a0377b42d6dbb6d5) and ESP-IDF v6.1.1. It uses 1,044,128 of 1,536,000 bytes in the 1,500 KiB factory slot at 0x10000. That leaves **491,872 bytes (32.02%)** for application growth. This measures flash space only. Runtime memory is unmeasured.

The first large-slot run terminated at 124/905. Missing ROM symbols affected GDB setup. The foreground incremental build regenerated the source ZIP, completed 780/780 steps and exited 0. The [image checker](scripts/check_image.py) verified the pinned SDK, ESP32-S3 target, 8 MB layout, partition table and image digests. Esptool verified the checksum and validation hash. The app descriptor's ELF digest matched the local ELF.

| Verified output | Bytes | SHA-256 |
|---|---:|---|
| bootloader.bin | 20,656 | `51c9b85649720015fb01b14739a25712594b16f2338e423a25e5c89b4b0bb715` |
| partition-table.bin | 3,072 | `5295e8c42d6fb5f95e4e8a185932c6191d27cfc5078322475347e40e71af815a` |
| pocketlte-cardputer-adv.bin | 1,044,128 | `b3901637f44df398231b8ab7595b368e06375d91e7ed699951b5bb5bae360a30` |
| web/index.html | 6,440 | `a5717bd25bb0fe5ece96852c7e566db3adc1b70f6552e257bc20508828c4cbb6` |
| esp-idf/main/source.zip | 125,967 | `7d58ead4a7063e4e76bd866d674b6a73fed148c401e29659386c77375252d534` |

The page and ZIP each occurred exactly once, byte for byte, at file offsets 0x322cc and 0x136b8 in the application binary. The embedded ZIP passed CRC checks, matched a fresh [source export](web/source.py) and contained all 76 [listed files](web/sources.txt) in order, each identical to its Git blob at the linked revision. This report changes a packaged file, so future builds will have different hashes.

Extracting the ZIP directly from the app into a clean temporary directory on the Pi and running `make -j2 pi-test` passed UI navigation, all six Pi tests and all three web tests. The page script received 18/18 matching loopback replies (864 payload bytes) and Stop cancelled the next run. Wi-Fi stayed up as the default route. No LAN exposure, hotspot, flashing, physical RF experiment or release.

**Open hardware checks.** The web image has no LTE driver. The receive-only reference is separate. After hardware authorization, verify display and keys with the radio off first. A separate [phone test](docs/decisions/004-web.md) must establish join, page rendering, source download, password rotation and shutdown on Del, disconnect and expiry. Pi LAN access over Wi-Fi and Ethernet is unverified.
