// SPDX-License-Identifier: AGPL-3.0-or-later
#include "cardputer_adv.h"
#include "ui/view.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" void app_main() {
    static pocket::Controller ui;
    if (!adv_init()) return;
    adv_probe_imu();
    auto next=adv_now_us()+1000000;
    bool dirty=true;
    for (;;) {
        auto now=adv_now_us();
        auto before=ui.page;
        adv_edge_t e{};
        if (adv_take_stop()) {
            adv_screen_changed();
            ui.help=false;
            ui.key(ADV_DEL);
            dirty=true;
        } else if (adv_poll(&e)) {
            ui.key(e.key);
            dirty=true;
        }
        if (before!=ui.page) {
            adv_screen_changed();
            next=now+1000000;
        }
        if (now>=next) {
            next+=1000000;
            ui.tick();
            dirty=true;
        }
        if (dirty) {
            const auto hw=adv_status();
            ui.keyboard=hw.keyboard;
            ui.imu=hw.imu_identified;
            for(int y=0;y<ADV_HEIGHT;y+=ADV_ROWS) {
                int rows=std::min(int(ADV_ROWS),ADV_HEIGHT-y);
                auto *pixels=adv_strip();
                if (!pixels) return;
                pocket::Strip strip{pixels,y,rows};
                strip.draw(ui);
                if (!strip.fits || !adv_present(y,rows)) return;
            }
            dirty=false;
        }
        vTaskDelay(pdMS_TO_TICKS(10)+1);
    }
}
