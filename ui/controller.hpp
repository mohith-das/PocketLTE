// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "studies/signal.hpp"
#include "studies/pairs.hpp"

namespace pocket {
enum class Page { Home, Client, Host, Studies, Tools, Meter, Compare, Lab, Phone,
                  External, Study, Replay, Check, Card, About, Web };
struct Item { const char *title; Page next; };
inline constexpr Item menus[][4] = {
    {{"CLIENT",Page::Client},{"HOST",Page::Host},{"STUDIES",Page::Studies},{"TOOLS",Page::Tools}},
    {{"RX METER",Page::Meter},{"COMPARE A/B",Page::Compare},{"LAB CLIENT",Page::Lab},{"STATUS",Page::About}},
    {{"WEB UI",Page::Web},{"PHONE DEMO",Page::Phone},{"PRIVATE LTE",Page::External},{}},
    {{"TX/RX STUDY",Page::Study},{"COMPARE A/B",Page::Compare},{"REPLAY PHONE",Page::Replay},{}},
    {{"ADV CHECK",Page::Check},{"CARD STATUS",Page::Card},{"ABOUT",Page::About},{}}
};
inline constexpr int lengths[] = {4,4,3,3,3};
inline constexpr int rtt[] = {16,23,14,21,12,19,10,-1,24,15,22,13,20,11,18,-1,16,23};
struct Phone {
    unsigned sent=0, replies=0;
    bool running=false, details=false;
    unsigned bytes() const { return sent*32+replies*16; }
    void tick() {
        if (!running) return;
        replies += rtt[sent++]>=0;
        if (sent==18) running=false;
    }
};

struct Controller {
    Page page=Page::Home, parent=Page::Home;
    int selected=0;
    unsigned elapsed=0;
    bool help=false, hold=false, large=false, keyboard=false, imu=false, notice=false;
    Meter meter{}, frozen{};
    Comparison ab{};
    Pairs pairs{};
    Phone phone{};
    bool menu() const { return page<=Page::Tools; }
    int index() const { return static_cast<int>(page); }
    void open(Page next) {
        if (menu()) parent=page;
        selected=0;
        page=next;
        elapsed=0;
        help=hold=large=notice=false;
        meter={}; frozen={}; ab={}; pairs={}; phone={};
        if (page==Page::Replay) phone.running=true;
    }
    void key(int k) {
        if (k=='\b') {
            if (help) help=false;
            else if (page!=Page::Home) open(menu()?Page::Home:parent);
            return;
        }
        if (k=='H') { help=!help; return; }
        if (help) return;
        notice=k=='R'||k=='E';
        if (menu()) {
            int n=lengths[index()];
            if (k=='W'||k=='S') selected=(selected+(k=='W'?n-1:1))%n;
            if (k=='\n') open(menus[index()][selected].next);
        } else if (page==Page::Meter) {
            if (k==' ') { hold=!hold; if (hold) frozen=meter; }
            if (k=='L') large=!large;
            if (k=='C') open(Page::Compare);
        } else if (page==Page::Compare && k=='\n') ab.enter();
        else if (page==Page::Study && k=='\n' && pairs.closed) pairs={};
        else if ((page==Page::Phone||page==Page::Replay) && k=='\n') {
            if (!phone.sent) phone.running=true;
            else phone.details=!phone.details;
        }
    }
    // A synthetic one-second clock. Neither observations nor replay can issue controls.
    void tick() {
        ++elapsed;
        if (page==Page::Meter) {
            int v=int((elapsed*7)%13)-5;
            Reading r{float(v),float(v-3),Motion::Still,Continuity::Same};
            if (elapsed%20>=15 && elapsed%20<=17) r.snr_db.reset();
            meter.tick(r);
        }
        if (page==Page::Compare) {
            bool b=ab.stage==Comparison::Stage::B;
            ab.tick({b?4.f:-2.f,{},Motion::Still,Continuity::Same});
        }
        if (page==Page::Study && !pairs.closed) {
            pairs.add(simulated_pair(pairs.counted+1));
            if (!pairs.pending()) pairs.stop();
        }
        phone.tick();
    }
};
} // namespace pocket
