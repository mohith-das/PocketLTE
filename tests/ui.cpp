// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ui/view.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace pocket;

static void frame(const Controller& u,const char *path=nullptr) {
    uint16_t strip[240*12+2]{};
    std::ofstream file;
    if(path) { file.open(path,std::ios::binary); assert(file); file<<"P6\n240 135\n255\n"; }
    for(int y=0;y<135;y+=12) {
        int n=std::min(12,135-y);
        strip[0]=strip[n*240+1]=12345;
        Strip s{strip+1,y,n};
        s.draw(u);
        assert(s.fits && strip[0]==12345 && strip[n*240+1]==12345);
        if(path) for(int i=1;i<=n*240;++i) {
            unsigned v=strip[i];
            file.put((v>>11)*255/31).put(((v>>5)&63)*255/63).put((v&31)*255/31);
        }
    }
}
int main() {
    Controller u;
    for(int m=0;m<5;m++) {
        u.open(Page(m));
        for(int j=0;j<lengths[m];j++) {
            frame(u); u.key('\n'); frame(u); u.key('H'); frame(u); u.key('H'); u.key('\b');
            assert(u.page==Page(m)); u.selected=j; u.key('S');
        }
    }
    u.open(Page::Home); frame(u,"build/home.ppm");
    u.key('\n'); u.key('\n'); assert(u.page==Page::Meter);
    frame(u,"build/search.ppm");
    for(int i=0;i<14;++i) u.tick();
    u.key(' '); u.key('L'); auto saved=u.frozen.visible();
    for(int i=0;i<3;i++) u.tick();
    assert(!u.meter.visible() && saved && u.frozen.visible()==saved);
    frame(u,"build/hold.ppm"); u.key(' '); frame(u,"build/stale.ppm");
    u.tick(); assert(u.meter.visible()); u.key('L'); frame(u,"build/meter.ppm");
    u.key('C'); u.key('\n');
    for(int i=0;i<17;++i) u.tick();
    assert(u.ab.stage==Comparison::Stage::Move); frame(u,"build/move.ppm");
    u.tick(); u.key('\n');
    for(int i=0;i<17;++i) u.tick();
    assert(u.ab.difference()==6); frame(u,"build/compare.ppm");
    u.key('\b'); assert(u.page==Page::Client);
    u.open(Page::Study);
    for(int i=0;i<20;i++) u.tick();
    assert(u.pairs.closed && u.pairs.verified==18); frame(u,"build/study.ppm");
    u.open(Page::Phone); u.tick(); assert(!u.phone.sent); u.key('\n');
    for(int i=0;i<18;i++) u.tick();
    assert(u.phone.sent==18 && u.phone.replies==16 && u.phone.bytes()==832);
    frame(u,"build/phone.ppm"); u.key('\n'); frame(u,"build/details.ppm");
    u.key('\b'); u.tick(); assert(!u.phone.running && !u.phone.sent);
    u.open(Page::Replay); u.tick(); assert(u.phone.sent==1); frame(u,"build/replay.ppm");
    u.open(Page::Lab); u.key('R'); frame(u,"build/blocked.ppm");
    std::cout<<"PASS UI navigation, hold, stale, A/B, pairs, phone, replay, strip bounds. Controller "
             <<sizeof(u)<<" host bytes\n";
}
