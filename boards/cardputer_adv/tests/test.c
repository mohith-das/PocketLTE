// SPDX-License-Identifier: AGPL-3.0-or-later
#include "logic.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static struct {
    unsigned count, index, ack, reads;
    uint8_t fifo[10];
    bool overflow, late, nack, fail_ack;
} fake;

static bool read8(uint8_t reg, uint8_t *v)
{
    switch (reg) {
    case 2:
        ++fake.reads;
        *v = (fake.overflow || (fake.late && fake.reads > 1)) ? 9 : 1;
        return true;
    case 3: *v = fake.count; return true;
    case 4:
        assert(fake.index < 10);
        *v = fake.fifo[fake.index++];
        return !fake.nack;
    default: assert(false); return false;
    }
}

static bool write8(uint8_t reg, uint8_t v)
{
    assert(reg == 2 && v == 1);
    ++fake.ack;
    return !fake.fail_ack;
}

static void load(unsigned count, uint8_t raw)
{
    memset(&fake, 0, sizeof fake);
    fake.count = count;
    memset(fake.fifo, raw, sizeof fake.fifo);
}

static adv_result_t step(adv_input_t *s, int64_t now, bool low)
{
    adv_batch_t b;
    adv_result_t r = adv_drain(&b, read8, write8);
    if (r != GOOD) assert(!b.count);
    adv_accept(s, r, &b, low, now);
    return r;
}

static void one(adv_input_t *s, int raw, int64_t now)
{
    load(1, raw);
    assert(step(s, now, false) == GOOD && fake.ack == 1);
}

static void keys(void)
{
    static const uint8_t printed[56] =
        "\x60" "1234567890-=\b"
        "\tQWERTYUIOP[]\\"
        "\200\201ASDFGHJKL;'\n"
        "\202\203\204ZXCVBNM,./ ";
    uint64_t seen = 0;
    for (unsigned raw = 0; raw < 256; ++raw) {
        adv_input_t s = {0};
        unsigned code = raw & 127;
        load(1, raw);
        if (!code || code > 68 || (code - 1) % 10 >= 8) {
            assert(step(&s, 0, false) == MALFORMED && s.stop && !s.size);
            continue;
        }
        if (!(raw & 128)) {
            assert(step(&s, 0, false) == GOOD && !s.size && !s.status.held);
            continue;
        }
        adv_edge_t e;
        assert(step(&s, 13, false) == GOOD && adv_next(&s, &e));
        assert(e.position < 56 && printed[e.position] == e.key && e.time_us == 13 && !e.repeat);
        assert(s.status.held == (UINT64_C(1) << e.position));
        assert(!(seen & s.status.held));
        seen |= s.status.held;
        one(&s, raw, 15);
        assert(!adv_next(&s, &e));
        one(&s, code, 16);
        assert(!adv_next(&s, &e) && !s.status.held);
        one(&s, raw, 17);
        assert(adv_next(&s, &e));
    }
    assert(seen == (UINT64_C(1) << 56) - 1);
}

static void behavior(void)
{
    adv_input_t s = {0};
    adv_edge_t e;
    one(&s, 128+12, 0);
    assert(adv_next(&s, &e) && e.key == 'W');
    load(0, 0);
    step(&s, 449999, false);
    assert(!s.size);
    step(&s, 450000, false);
    assert(adv_next(&s, &e) && e.repeat && e.key == 'W');
    adv_change(&s);
    one(&s, 128+12, 600000);
    assert(!s.size);
    one(&s, 12, 700000);
    one(&s, 128+17, 800000);
    assert(adv_next(&s, &e) && e.key == 'S');
    load(0, 0);
    step(&s, 3800000, false);
    assert(!s.size && !s.nav);
    one(&s, 128+67, 4000000);
    one(&s, 128+65, 4000001);
    assert(s.stop && adv_next(&s, &e) && e.key == ADV_DEL && !s.size);
    adv_change(&s);
    assert(s.stop);
    load(0, 0);
    step(&s, 5000000, false);
    assert(!s.size);
}

static void faults(void)
{
    adv_input_t s = {0};
    for (int i = 0; i < 6; ++i) {
        s.stop = false;
        one(&s, 128+7, 0);
        assert(s.status.held);
        load(2, 128+67);
        switch (i) {
        case 0: fake.overflow = true; break;
        case 1: fake.late = true; break;
        case 2: fake.nack = true; break;
        case 3: fake.fail_ack = true; break;
        case 4: fake.count = 11; break;
        case 5: fake.fifo[1] = 0; break;
        }
        assert(step(&s, 1, false) != GOOD);
        assert(!s.size && !s.status.held && s.stop && !s.status.keyboard);
    }
    assert(s.status.overflows == 2 && s.status.io_errors == 2 && s.status.malformed == 2);
    load(0, 0);
    for (int i = 0; i < 4; ++i) step(&s, i, true);
    assert(!s.status.keyboard && s.status.stuck_irq == 1);
    load(10, 128+67);
    assert(step(&s, 5, false) == GOOD && fake.index == 10 && s.status.keyboard && s.size == 1);
    for (unsigned i = 0; i < ADV_QUEUE; ++i) {
        one(&s, 67, 6);
        one(&s, 128+67, 7);
    }
    assert(!s.size && s.stop && s.status.queue_peak == ADV_QUEUE);
    assert(s.status.queue_losses == ADV_QUEUE + 1 && !s.status.held);
}

int main(void)
{
    keys();
    behavior();
    faults();
    assert(adv_valid_strip(0, 12) && adv_valid_strip(132, 3));
    assert(!adv_valid_strip(132, 4) && !adv_valid_strip(-1, 1));
    assert(!adv_valid_strip(0, 0) && !adv_valid_strip(0, 13));
    assert(!adv_valid_strip(INT_MAX, 1) && !adv_valid_strip(INT_MIN, INT_MIN));
    assert(adv_check_volume(false, true, 1) == ADV_SD_ERROR);
    assert(adv_check_volume(true, false, 1) == ADV_SD_UNSUPPORTED);
    assert(adv_check_volume(true, true, 0) == ADV_SD_FULL);
    assert(adv_check_volume(true, true, 1) == ADV_SD_READY);
    puts("PASS: 256 event bytes, 56 keys, repeat, stop, FIFO faults, strip and volume bounds");
}
