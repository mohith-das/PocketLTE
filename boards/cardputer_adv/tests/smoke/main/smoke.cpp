// SPDX-License-Identifier: AGPL-3.0-or-later
// Compile/link check. If separately approved on hardware, draw a one-pixel
// frame with red, green and blue bands. No storage writes or radio operation.
#include "cardputer_adv.h"

extern "C" void app_main(void)
{
    if (!adv_init()) return;
    constexpr uint16_t colors[] = {0xf800, 0x07e0, 0x001f};
    for (int y = 0; y < ADV_HEIGHT; y += ADV_ROWS) {
        int n = ADV_HEIGHT - y;
        if (n > ADV_ROWS) n = ADV_ROWS;
        auto strip = adv_strip();
        if (!strip) return;
        for (int i = 0; i < n; ++i) {
            for (int x = 0; x < ADV_WIDTH; ++x) {
                bool border = !x || x == ADV_WIDTH - 1 || y+i == 0 || y+i == ADV_HEIGHT - 1;
                strip[i*ADV_WIDTH+x] = border ? 0xffff : colors[x / 80];
            }
        }
        if (!adv_present(y, n)) return;
    }
    adv_edge_t edge{};
    (void)adv_poll(&edge);
    (void)adv_status();
}
