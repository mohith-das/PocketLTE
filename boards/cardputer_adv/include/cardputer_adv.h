// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { ADV_WIDTH = 240, ADV_HEIGHT = 135, ADV_ROWS = 12, ADV_KEYS = 56,
       ADV_DEL = '\b', ADV_ENTER = '\n', ADV_FN = 128, ADV_SHIFT,
       ADV_CTRL, ADV_OPT, ADV_ALT };
typedef struct {
    uint8_t key; // uppercase ASCII or ADV_* above
    uint8_t position; // physical row * 14 + column
    bool repeat;
    int64_t time_us;
} adv_edge_t;

typedef enum {
    ADV_SD_UNMOUNTED, ADV_SD_BUSY, ADV_SD_READY, ADV_SD_FULL, ADV_SD_UNSUPPORTED,
    ADV_SD_UNAVAILABLE, ADV_SD_ERROR, ADV_SD_EJECTED
} adv_sd_t;
typedef struct {
    bool keyboard, irq, lcd, imu_identified;
    bool motion_known, moving, battery_known;
    int battery_mv;
    uint32_t overflows, io_errors, stuck_irq, malformed, queue_losses, queue_peak;
    uint64_t held;
    adv_sd_t sd;
} adv_status_t;

// Once per boot. Returns whether LCD and keyboard worker started.
// Peripheral presence is asynchronous. Read status for current health.
bool adv_init(void);
int64_t adv_now_us(void);
adv_status_t adv_status(void);
bool adv_poll(adv_edge_t *out);
void adv_screen_changed(void); // discard pending navigation and disarm repeat
bool adv_take_stop(void); // independent latch for Del or input loss
void adv_probe_imu(void); // optional, asynchronous identity check only
int adv_adc_pin_mv(void); // diagnostic only, -1 unknown, NOT battery voltage

// Single UI task. Fill native-endian pixels, present, then reacquire.
uint16_t *adv_strip(void);
bool adv_present(int y, int rows);

// Single writer. Use /sd/PLAB. No accessories on the expansion connector.
#define ADV_MOUNT "/sd"
adv_sd_t adv_sd_status(void);
bool adv_sd_mount(void);
void adv_sd_fault(bool full);
bool adv_sd_unmount(bool all_synced_and_closed);
#ifdef __cplusplus
}
#endif
