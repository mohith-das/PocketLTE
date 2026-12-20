// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "cardputer_adv.h"
enum { ADV_FIFO = 10, ADV_QUEUE = 16 };
typedef struct {
    adv_status_t status;
    adv_edge_t queue[ADV_QUEUE];
    unsigned head, size, low_count;
    uint8_t nav;
    int64_t repeat_at, repeat_end;
    bool stop;
} adv_input_t;
typedef enum { GOOD, IO_ERROR, OVERFLOW, MALFORMED, STUCK } adv_result_t;
typedef struct {
    uint8_t raw[ADV_FIFO], count;
} adv_batch_t;
typedef bool (*adv_read_t)(uint8_t reg, uint8_t *value);
typedef bool (*adv_write_t)(uint8_t reg, uint8_t value);
adv_result_t adv_drain(adv_batch_t *batch, adv_read_t read8, adv_write_t write8);
void adv_accept(adv_input_t *s, adv_result_t result, const adv_batch_t *batch,
                bool low, int64_t now);
void adv_change(adv_input_t *s);
bool adv_next(adv_input_t *s, adv_edge_t *out);
bool adv_valid_strip(int y, int rows);
adv_sd_t adv_check_volume(bool readable, bool fat32, uint32_t free_clusters);
bool adv_display_start(void);
bool adv_display_ready(void);
