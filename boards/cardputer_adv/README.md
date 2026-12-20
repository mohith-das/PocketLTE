# PocketLTE • Cardputer-Adv K132-Adv

New native component, 2026-12-19, AGPL-3.0-or-later. Stamp-S3A ESP32-S3FN8,
8 MB flash, no PSRAM dependency. No board auto-detection. Confirm the SKU and
revision physically before running. Leave expansion empty and G0 free.

## Build and integrate

From the repository root run the portable tests, then use an environment with
the [locked SDK](../../dependencies.lock.json) activated for the independent
ESP-IDF 6.1.1 link check. Neither command flashes a device.

```sh
boards/cardputer_adv/tests/run.sh
boards/cardputer_adv/tests/run.sh -fsanitize=undefined,bounds -fno-sanitize-recover=all
idf.py -C boards/cardputer_adv/tests/smoke -DIDF_TARGET=esp32s3 build
```

For the production project append the absolute boards/cardputer_adv directory
to EXTRA_COMPONENT_DIRS before including project.cmake. Add PRIV_REQUIRES
cardputer_adv in main. Select CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y. See
[smoke.cpp](tests/smoke/main/smoke.cpp) for the C++ entry point and
[cardputer_adv.h](include/cardputer_adv.h) for the C ABI.

* Call adv_init once. False means the LCD or input task could not start.
  Check adv_status() even after true. Keyboard health updates asynchronously,
  irq=false means fallback polling, lcd=true means driver ready only.
  adv_now_us() returns monotonic microseconds since boot.
* One UI task fills adv_strip() with row-major host-endian RGB565, then calls
  adv_present(y, rows) for 1–12 full rows. The final strip is (132,3).
  Reacquire the pointer each time. DMA completion blocks only that task.
  On transfer failure stop drawing until reboot. A late DMA may own the strip.
  SPI3 at 40 MHz uses MOSI 35, CLK 36, CS 37, DC 34, reset 33.
  Landscape uses swapped axes, MX, inversion and a provisional (40,53) gap.
  GPIO38 enables both backlight and RGB supply. Leave brightness fixed pending
  measurements. Static pixel storage is 240 × 12 × 2 = 5,760 bytes.
* Drain adv_poll(&edge) on the UI task. Use 'W', 'S', ADV_ENTER, ADV_DEL,
  'H', ' ', 'L', 'C', 'R', 'E'. Other keys are diagnostic. The physical key
  number is position (0–55 in printed row order). No shortcut arms TX.
  Ignore repeat outside navigation, including password prompts. W/S repeat
  after 450 ms at 120 ms intervals for at most 3 s. On transitions call
  adv_screen_changed() to discard pending edges and suppress held keys.
  The held mask tracks releases. Times are drain times, not switch timestamps.
* A separate supervisor is the sole consumer of adv_take_stop(). Del,
  overflow, malformed input, queue saturation, stuck IRQ and I²C failure latch
  stop independently of the UI queue. Also require healthy current input.
  This software flag cannot prove a physical cutoff or authorize operation.
* GPIO11 falling edge only wakes the 4,096-byte-stack keyboard task.
  That task alone owns SDA8/SCL9, reads 0x34 in batches up to ten,
  checks overflow before and after, acknowledges only the key bit and polls
  even if IRQ fails. Four low/empty cycles invalidate key state and trigger
  reconfiguration. A fault flushes uncertain input, including modifiers.
  The 16-edge queue is static. Counters distinguish hardware overflow events,
  invalid batches, I/O failures and queue discards. Lost hardware event counts
  are unknown. Never turn a missing event into a positive action.
* adv_probe_imu() requests a bounded, idle-only BMI270 ID check (0x68/69).
  imu_identified is the last probe result. No motion classification, codec
  initialization or sensor firmware upload. Render Motion unchecked.
  adv_adc_pin_mv() is a manual diagnostic outside timing-sensitive work.
  ADC1_CH9 GPIO10 uses curve calibration and a ten-sample trimmed mean.
  A failure returns -1. Keep battery and motion fields hidden behind their
  known flags. Pin millivolts cannot establish battery volts or charge.

## Card ownership

A single persistent writer task calls all mutating adv_sd_* functions.
Only adv_sd_status() is intended for concurrent readers. Explicitly call
adv_sd_mount() before recording. SPI2 uses CS12, MOSI14, CLK40, MISO39.
The latter three pins reach expansion. The driver requests no formatting,
uses disk status checks and checks the actual mounted drive's FatFs type
and available clusters. READY permits a writer preflight at /sd/PLAB.
It does not guarantee writable media or sufficient space for a run.
UNAVAILABLE combines no response and failed mount because there is no
dedicated presence signal. UNSUPPORTED means a mounted non-FAT32 volume.

For any failed write, short write, removal, sync or close failure, inhibit
recording immediately, call adv_sd_fault(full), report RAM only and notify
the supervisor directly. Stop appends, drain, sync, close every handle and
finalize the run before unmount. Call adv_sd_unmount(true) only after clean
completion. On failure close all handles first and use false for cleanup.
Only a true return with ADV_SD_EJECTED warrants Safe to remove. Failed
teardown locks out remount until reboot. No automatic restart or file reuse.
This component does not create runs, flush files or verify a completion marker.

## Evidence still required

Host tests use a register FIFO and storage doubles. They check logic and
public header compatibility only. Record commit, hardware revision, fixture,
power, expected and observed outcomes per [matrix](../../docs/verification.md).

1. Cross-build and inspect size, link map and stack margins. On an approved
   board verify all four white border edges, RGB order, rotation, last three
   rows, QR readability and GPIO38 effects. Check USB recovery separately.
2. Test each physical key, chords, held navigation across transitions,
   rapid Del under display and SD load, lost IRQ, overflow, stuck low and
   I²C timeout. Measure p95 key-to-display against 150 ms and independent
   stop latency. Compare with and without IMU probes.
3. Check BMI270 ID, disconnection and recovery. Motion needs a reviewed
   sensor configuration, stationary/moving calibration and exclusion of
   transitions. Measure divider and ADC against a meter on battery and USB.
4. On expendable media try no card, FAT16, FAT32, full, write-protected,
   removal, delays, interruption, remount and clean eject. Verify preserved
   files and independent desktop reads. Repeat ten cold boots and the
   60-minute integrated soak for each power source. Capture heap minimum,
   largest block, task margins, queue peak, losses, stalls and p95 jitter.

## Sources checked 2026-12-19

[M5 wiring and recovery](https://docs.m5stack.com/en/core/Cardputer-Adv),
[M5Cardputer matrix driver](https://github.com/m5stack/M5Cardputer/blob/3723771759bd9f329b12aa5a889cba6d36917683/src/utility/Keyboard/KeyboardReader/TCA8418.cpp)
and [key legends](https://github.com/m5stack/M5Cardputer/blob/3723771759bd9f329b12aa5a889cba6d36917683/src/utility/Keyboard/Keyboard.h)
(M5Stack Technology CO LTD, MIT, reference only),
[TI FIFO and register specification](https://www.ti.com/lit/ds/symlink/tca8418.pdf),
[M5GFX panel parameters](https://github.com/m5stack/M5GFX/blob/504242a08f9f0518455596316cd83e92c66aeb10/src/board_detect/m5/generated/esp32s3_board_data.hpp),
[ESP-IDF ST7789](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_lcd/src/esp_lcd_panel_st7789.c)
and [FatFs lifecycle](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/fatfs/vfs/vfs_fat_sdmmc.c).
No Arduino or M5 library is linked.
