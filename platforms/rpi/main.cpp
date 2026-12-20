// SPDX-License-Identifier: AGPL-3.0-or-later
// Raspberry Pi Linux front end, 2026-12-20. No GPIO, radio or network access.
#include "ui/view.hpp"
#include <cerrno>
#include <chrono>
#include <csignal>
#include <iostream>
#include <poll.h>
#include <string_view>
#include <termios.h>
#include <unistd.h>

int phone_stream();
namespace {
using namespace pocket;
using namespace std::chrono;
using std::cout;
using std::string_view;

constexpr char usage[] =
    "PocketLTE | Raspberry Pi Linux | SIM only | radio off\n"
    "  pocketlte-pi                     Interactive terminal (Q quits)\n"
    "  pocketlte-pi --demo SCENE        Deterministic summary\n"
    "  pocketlte-pi --frame SCENE       240x135 RGB PPM to stdout\n"
    "  pocketlte-pi --phone-jsonl       SIM phone stream to stdout\n"
    "  Scenes: home meter stale compare study phone details replay\n";

bool scenario(Controller& u, string_view name) {
    auto advance=[&](int ticks) { while(ticks-->0) u.tick(); };
    if (name=="home") return true;
    if (name=="meter" || name=="stale") {
        u.open(Page::Meter);
        advance(name=="meter" ? 18 : 17);
        if (name=="stale") u.key('L'); // Same large-digit frame as tests/ui.cpp.
    } else if (name=="compare") {
        u.open(Page::Compare);
        u.key('\n'); advance(17); advance(1); u.key('\n'); advance(17);
    } else if (name=="study") {
        u.open(Page::Study); advance(20);
    } else if (name=="phone" || name=="details") {
        u.open(Page::Phone); u.key('\n'); advance(18);
        if (name=="details") u.key('\n');
    } else if (name=="replay") {
        u.open(Page::Replay); advance(1);
    } else return false;
    return true;
}

int frame(const Controller& u) {
    uint16_t pixels[240*12];
    cout<<"P6\n240 135\n255\n";
    for (int y=0;y<135;y+=12) {
        int rows=std::min(12,135-y);
        Strip strip{pixels,y,rows};
        strip.draw(u);
        if (!strip.fits) return 1;
        for (int i=0;i<240*rows;i++) {
            unsigned v=pixels[i];
            cout.put((v>>11)*255/31).put(((v>>5)&63)*255/63).put((v&31)*255/31);
        }
    }
    return cout.flush() ? 0 : 1;
}

const char* label(const Item& item) {
    switch (item.next) {
    case Page::Check: return "PI BUILD";
    case Page::Card: return "EXPORT HELP";
    case Page::Phone: return "PHONE DEMO";
    case Page::Lab: return "LAB CLIENT (unavailable)";
    case Page::External: return "PRIVATE LTE (unavailable)";
    default: return item.title;
    }
}

void show(const Controller& u) {
    cout<<"PocketLTE  /  Raspberry Pi  /  "
        <<(u.page==Page::Replay?"REPLAY (SIM)":"SIM")<<"  /  Radio OFF  /  RAM only\n"
        <<"--------------------------------------------------------------\n";
    if (u.help) {
        cout<<"W/S move  Enter select  Backspace cancel  H close help\n"
            <<"Meter: Space freezes the view, C compares, L toggles history.\n"
            <<"Phone: Enter starts the demo, then toggles recent exchanges.\n";
    } else if (u.menu()) {
        for(int i=0;i<lengths[u.index()];i++)
            cout<<(i==u.selected?" > ":"   ")<<label(menus[u.index()][i])<<'\n';
    } else switch(u.page) {
    case Page::Meter: {
        const Meter& m=u.hold?u.frozen:u.meter;
        cout<<"RX meter   SNR ";
        if(auto v=m.visible()) cout<<*v; else cout<<"--";
        cout<<" dB   Relative ";
        if(m.visible() && m.relative) cout<<*m.relative; else cout<<"--";
        cout<<" dB   Age ";
        if(m.last) cout<<m.age<<" s"; else cout<<"--";
        cout<<(u.hold?"   HELD\n":"\n");
        if (!u.large) {
            cout<<"60 s history, gaps are blank, scale -10 to +10 dB\n";
            for (unsigned i=0;i<60;i++) {
                auto v=m.slot(i);
                cout<<(v?".:-=+*#%@"[int((std::clamp(*v,-10.f,10.f)+10)*0.4f)]:' ');
            }
            cout<<'\n';
        }
        cout<<"Space hold/resume   C compare   L toggle history\n";
        break;
    }
    case Page::Compare: {
        static constexpr const char* phase[]={"Enter to start A","Settling A","Measuring A",
            "Move to B, then Enter","Settling B","Measuring B","Complete","Inconclusive"};
        cout<<"A/B   "<<phase[int(u.ab.stage)]<<'\n';
        for(auto w:{&u.ab.a,&u.ab.b}) {
            cout<<(w==&u.ab.a?"A":"B")<<"  "<<w->valid<<"/15 valid  ";
            if(auto v=w->median()) cout<<*v<<" dB"; else cout<<"--";
            cout<<'\n';
        }
        if(auto d=u.ab.difference()) cout<<"B minus A: "<<(*d>=0?"+":"")<<*d<<" dB\n";
        break;
    }
    case Page::Study:
        cout<<"TX/RX simulation   "<<u.pairs.verified<<"/20 verified   "
            <<u.pairs.observed<<" observed   "<<u.pairs.misses<<" missed\n"
            <<(u.pairs.closed?"Enter to repeat":"Running")<<'\n';
        break;
    case Page::Phone: case Page::Replay: {
        const auto& p=u.phone;
        if(!p.sent && !p.running) { cout<<"Enter to start synthetic phone messages. No network.\n"; break; }
        cout<<p.sent<<(p.sent==1?" request   ":" requests   ")
            <<p.replies<<(p.replies==1?" reply   ":" replies   ")<<p.bytes()<<" bytes   "
            <<p.sent-p.replies<<" missed\n";
        if(p.details) for(unsigned i=p.sent>5?p.sent-5:0;i<p.sent;i++) {
            cout<<"  "<<i+1<<"  ";
            if(rtt[i]<0) cout<<"deadline missed"; else cout<<rtt[i]<<" ms";
            cout<<'\n';
        }
        cout<<(p.running?"Running":"Complete")<<"   Enter toggles last five\n";
        break;
    }
    case Page::Web:
        cout<<"Start the local web UI from the repository with make pi-web.\n"
            <<"No network changes. See platforms/rpi for LAN options.\n"; break;
    case Page::Check: cout<<"Linux terminal build. No board sensors or RF driver.\n"; break;
    case Page::Card: cout<<"Export a fresh simulation from your shell with\n"
                          "  ./build/pocketlte-pi --phone-jsonl > phone.jsonl\n"; break;
    case Page::About: cout<<"PocketLTE / AGPL-3.0-or-later\nhttps://github.com/mohith-das/PocketLTE\n"; break;
    default: cout<<"Unavailable. No live radio or provider.\n"; break;
    }
    if(u.notice) cout<<"No card writer or eject control on Pi. See Tools > Export help.\n";
    cout<<"\nW/S move   Enter select   Backspace back   H help   Q quit\n"<<std::flush;
}

volatile std::sig_atomic_t stopped=0;
void stop(int) { stopped=1; }

struct Terminal {
    termios saved{};
    bool active=false;
    bool start() {
        if(tcgetattr(STDIN_FILENO,&saved)) return false;
        termios t=saved;
        t.c_lflag &= ~(ICANON|ECHO);
        t.c_cc[VMIN]=1; t.c_cc[VTIME]=0;
        active=tcsetattr(STDIN_FILENO,TCSANOW,&t)==0;
        if(active) cout<<"\033[?1049h\033[?25l";
        return active;
    }
    ~Terminal() {
        if(active) {
            tcsetattr(STDIN_FILENO,TCSANOW,&saved);
            cout<<"\033[?25h\033[?1049l"<<std::flush;
        }
    }
};

int interact(Controller& u) {
    if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO)) {
        std::cerr<<usage; return 2;
    }
    for(int sig:{SIGINT,SIGTERM,SIGHUP,SIGTSTP,SIGQUIT}) std::signal(sig,stop);
    Terminal terminal;
    if(!terminal.start()) return 1;
    auto next=steady_clock::now()+seconds(1);
    bool dirty=true;
    while(!stopped) {
        auto now=steady_clock::now();
        if(now>=next) {
            u.tick();
            next+=seconds(1);
            dirty=!u.menu()||dirty;
        }
        if(dirty) { cout<<"\033[H\033[2J"; show(u); dirty=false; }
        pollfd fd{STDIN_FILENO,POLLIN,0};
        int rc=poll(&fd,1,std::clamp<int64_t>(duration_cast<milliseconds>(next-now).count()+1,0,250));
        if(rc<0) { if(errno==EINTR) continue; return 1; }
        if(!rc) continue;
        char k;
        if(!(fd.revents&POLLIN)||read(STDIN_FILENO,&k,1)!=1) break;
        if(k>='a'&&k<='z') k-='a'-'A';
        if(k=='Q'||k==4) break;
        if(k==127) k='\b';
        if(k=='\r') k='\n';
        auto before=u.page;
        u.key(k);
        if(before!=u.page) next=steady_clock::now()+seconds(1);
        dirty=true;
    }
    return 0;
}
} // namespace

int main(int argc,char** argv) {
    pocket::Controller u;
    if(argc==1) return interact(u);
    string_view mode=argv[1];
    if(argc==2 && mode=="--help") { cout<<usage; return 0; }
    if(argc==2 && mode=="--phone-jsonl") return phone_stream();
    if(argc==3 && scenario(u,argv[2])) {
        if(mode=="--demo") { show(u); return cout?0:1; }
        if(mode=="--frame" && !isatty(STDOUT_FILENO)) return frame(u);
    }
    std::cerr<<usage; return 2;
}
