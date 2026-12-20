// SPDX-License-Identifier: AGPL-3.0-or-later
#include "logic.h"

// Physical legends by TCA scan row, unlike the four printed rows.
// See README for the M5Stack wiring and TI event format.
static const uint8_t legends[7][8] = {
    {'\x60','\t',ADV_FN,ADV_CTRL,'1','Q',ADV_SHIFT,ADV_OPT},
    {'2','W','A',ADV_ALT,'3','E','S','Z'},
    {'4','R','D','X','5','T','F','C'},
    {'6','Y','G','V','7','U','H','B'},
    {'8','I','J','N','9','O','K','M'},
    {'0','P','L',',','-','[',';','.'},
    {'=',']','\'','/',ADV_DEL,'\\',ADV_ENTER,' '}
};

static uint8_t decode(uint8_t raw, uint8_t *position)
{
    unsigned code = (raw & 127u) - 1u;
    unsigned r = code / 10, c = code % 10;
    if (r >= 7 || c >= 8) return 0;
    *position = (c % 4) * 14 + 2 * r + c / 4;
    return legends[r][c];
}

// Stage a whole FIFO snapshot before publishing. Never clear an overflow
// arriving between the final status read and the key-only W1C acknowledgement.
adv_result_t adv_drain(adv_batch_t *b, adv_read_t read8, adv_write_t write8)
{
    uint8_t status, count, pos;
    b->count = 0;
    if (!read8(2, &status) || !read8(3, &count)) return IO_ERROR;
    if (status & 8) return OVERFLOW;
    count &= 15;
    if (count > ADV_FIFO) return MALFORMED;
    for (unsigned i = 0; i < count; ++i) {
        if (!read8(4, &b->raw[i])) return IO_ERROR;
        if (!decode(b->raw[i], &pos)) return MALFORMED;
    }
    if (!read8(2, &status)) return IO_ERROR;
    if (status & 8) return OVERFLOW;
    if ((status & 1) && !write8(2, 1)) return IO_ERROR;
    b->count = count;
    return GOOD;
}

void adv_change(adv_input_t *s)
{
    s->head = s->size = s->nav = 0;
}

static void invalidate(adv_input_t *s)
{
    adv_change(s);
    s->status.held = 0;
    s->stop = true;
    s->low_count = 0;
}

static bool enqueue(adv_input_t *s, adv_edge_t e)
{
    if (s->size == ADV_QUEUE) {
        s->status.queue_losses += s->size + 1;
        invalidate(s);
        return false;
    }
    s->queue[(s->head + s->size++) % ADV_QUEUE] = e;
    if (s->size > s->status.queue_peak) s->status.queue_peak = s->size;
    return true;
}

void adv_accept(adv_input_t *s, adv_result_t result, const adv_batch_t *b,
                bool low, int64_t now)
{
    if (result == GOOD && low && !b->count) {
        if (++s->low_count >= 4) result = STUCK;
    } else s->low_count = 0;
    s->status.keyboard = result == GOOD;
    if (result != GOOD) {
        if (result == OVERFLOW) ++s->status.overflows;
        if (result == IO_ERROR) ++s->status.io_errors;
        if (result == STUCK) ++s->status.stuck_irq;
        if (result == MALFORMED) ++s->status.malformed;
        invalidate(s);
        return;
    }
    for (unsigned i = 0; i < b->count; ++i) {
        uint8_t pos = 0, key = decode(b->raw[i], &pos);
        uint64_t mask = UINT64_C(1) << pos;
        if (!(b->raw[i] & 128)) {
            s->status.held &= ~mask;
            if (key == s->nav) s->nav = 0;
            continue;
        }
        if (s->status.held & mask) continue;
        s->status.held |= mask;
        if (key == ADV_DEL) {
            s->stop = true;
            adv_change(s);
        }
        if (!enqueue(s, (adv_edge_t){key,pos,false,now})) {
            s->status.queue_losses += b->count - i - 1;
            return;
        }
        if (key == 'W' || key == 'S') {
            s->nav = key;
            s->repeat_at = now + 450000;
            s->repeat_end = now + 3000000; // contain a lost release
        }
    }
    if (s->nav && now >= s->repeat_end) s->nav = 0;
    if (s->nav && now >= s->repeat_at && !s->size && !low) {
        enqueue(s, (adv_edge_t){s->nav, s->nav == 'W' ? 16 : 31, true, now});
        s->repeat_at = now + 120000;
    }
}

bool adv_next(adv_input_t *s, adv_edge_t *out)
{
    if (!out || !s->size) return false;
    *out = s->queue[s->head];
    s->head = (s->head + 1) % ADV_QUEUE;
    --s->size;
    return true;
}

bool adv_valid_strip(int y, int rows)
{
    return rows > 0 && rows <= ADV_ROWS && y >= 0 && y <= ADV_HEIGHT - rows;
}

adv_sd_t adv_check_volume(bool readable, bool fat32, uint32_t free_clusters)
{
    if (!readable) return ADV_SD_ERROR;
    if (!fat32) return ADV_SD_UNSUPPORTED;
    return free_clusters ? ADV_SD_READY : ADV_SD_FULL;
}
