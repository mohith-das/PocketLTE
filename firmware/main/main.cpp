// SPDX-License-Identifier: AGPL-3.0-or-later
#include "cardputer_adv.h"
#include "web.h"

#include "ui/view.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// The join secret exists only on the physical display. SIM, replay and the
// browser cannot enter this path. Returning to any other mode requires reboot.
static void local_web() {
    char password[21]{};
    if (!web_start(password)) web_stop(password);
    const auto end=adv_now_us()+600000000LL;
    int shown=-1;
    bool connected=false;
    while (adv_now_us()<end && !adv_take_stop()) {
        adv_edge_t edge{};
        if (adv_poll(&edge) && edge.key==ADV_DEL) break;
        const int remaining=int((end-adv_now_us()+999999)/1000000);
        const auto status=web_status();
        if (status.disconnected) break;
        if (remaining!=shown || status.joined!=connected) {
            connected=status.joined;
            shown=remaining;
            char timer[24];
            std::snprintf(timer,sizeof timer,"LTE OFF   %d S",remaining);
            for(int y=0;y<ADV_HEIGHT;y+=ADV_ROWS) {
                auto *pixels=adv_strip();
                if (!pixels) web_stop(password);
                int rows=std::min(int(ADV_ROWS),ADV_HEIGHT-y);
                pocket::Strip s{pixels,y,rows};
                s.rect(0,0,240,135,pocket::ink);
                s.rect(0,0,240,18,pocket::slate);
                s.text(8,5,"WIFI   WEB UI",1,pocket::mint);
                s.text(128,5,timer);
                if (!connected) {
                    s.text(8,24,"JOIN POCKETLTE",2);
                    s.text(8,47,"PASSWORD",1,pocket::amber);
                    s.text(8,61,password,1,pocket::mint);
                } else {
                    s.text(8,24,"PHONE CONNECTED",2);
                    char counts[40];
                    std::snprintf(counts,sizeof counts,"RECEIVED %u   SENT %u",
                                  status.received,status.replied);
                    s.text(8,47,"SESSION TOTALS",1,pocket::amber);
                    s.text(8,61,counts,1,pocket::mint);
                }
                s.text(8,83,"HTTP://192.168.4.1",2);
                s.text(8,105,"NO INTERNET   NO RECORDING");
                s.actions("DEL STOP","REBOOT");
                if (!s.fits || !adv_present(y,rows)) web_stop(password);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20)+1);
    }
    web_stop(password);
}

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
            if (ui.page==pocket::Page::Web && !ui.help && !e.repeat && e.key==ADV_ENTER)
                local_web();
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
