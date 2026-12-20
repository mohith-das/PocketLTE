// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "controller.hpp"
#include <cstdio>
#include <cstring>
namespace pocket {
// Each byte holds one five-pixel row, top first.
inline constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:-+/>?! ";
inline constexpr uint64_t glyphs[]={
0x0e11111f111111,0x1e11111e11111e,0x0f10101010100f,0x1e11111111111e,
0x1f10101e10101f,0x1f10101e101010,0x0f10101311110f,0x1111111f111111,
0x0e04040404040e,0x0702020212120c,0x11121418141211,0x1010101010101f,
0x111b1515111111,0x11191513111111,0x0e11111111110e,0x1e11111e101010,
0x0e11111115120d,0x1e11111e141211,0x0f10100e01011e,0x1f040404040404,
0x1111111111110e,0x11111111110a04,0x1111111515150a,0x11110a040a1111,
0x11110a04040404,0x1f01020408101f,
0x0e11131519110e,0x040c040404040e,0x0e11010204081f,0x1e01010e01011e,
0x02060a121f0202,0x1f10101e01011e,0x0e10101e11110e,0x1f010204080808,
0x0e11110e11110e,0x0e11110f01010e,0x00000000000606,0x00060600060600,
0x0000000e000000,0x0004041f040400,0x01010204081010,0x00100804081000,
0x0e110102040004,0x04040404040004,0};
static_assert(sizeof(glyphs)/8==sizeof(alphabet)-1);
constexpr uint16_t rgb(int c) {return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);}
constexpr auto ink=rgb(0x07141c), paper=rgb(0xf4f7f0), mint=rgb(0x64f3bd),
               amber=rgb(0xffb85e), fault=rgb(0xff8775), slate=rgb(0x17323e);
struct Strip {
    uint16_t *px;
    int top, rows;
    bool fits=true;
    void rect(int x,int y,int w,int h,uint16_t c) {
        if (x<0||x+w>240||y<0||y+h>135) { fits=false; return; }
        for(int j=std::max(y,top);j<std::min(top+rows,y+h);++j)
            std::fill_n(px+(j-top)*240+x,w,c);
    }
    void text(int x,int y,const char *s,int scale=1,uint16_t color=paper) {
        if (x+int(std::strlen(s))*6*scale>240 || y+7*scale>135) fits=false;
        if (y>=top+rows || y+7*scale<=top) return;
        for (;*s;++s,x+=6*scale) {
            const char *p=std::strchr(alphabet,*s);
            if (!p) { fits=false; continue; }
            auto bits=glyphs[p-alphabet];
            for(int j=0;j<7;++j) for(int i=0;i<5;++i)
                if ((bits>>((6-j)*8+4-i))&1) rect(x+i*scale,y+j*scale,scale,scale,color);
        }
    }
    void actions(const char *a,const char *b="DEL BACK") {
        text(8,122,a,1,mint);
        text(232-6*std::strlen(b),122,b);
    }
    void draw(const Controller &u) {
        static constexpr const char *titles[]={"POCKETLTE OS","CLIENT","HOST","STUDIES","TOOLS",
            "RX METER","COMPARE A/B","LAB CLIENT","WI-FI TEST","EXTERNAL LTE","TX/RX STUDY",
            "PHONE LOG","ADV CHECK","CARD","ABOUT","WEB UI"};
        char buf[48];
        rect(0,0,240,135,ink); rect(0,0,240,18,slate); rect(0,116,240,19,slate);
        text(7,5,u.page==Page::Replay?"REPLAY":"SIM",1,amber);
        text(52,5,titles[u.index()]);
        text(163,5,"TX OFF",1,mint); text(214,5,"RAM");
        if (u.help) {
            text(8,28,"KEY GUIDE",2,mint);
            text(8,58,"W/S MOVE    ENTER SELECT");
            text(8,75,u.page==Page::Meter?"SPACE HOLD   L LARGE   C COMPARE":"DEL CANCEL   H CLOSE HELP");
            text(8,92,"RADIO AND RECORDING UNAVAILABLE",1,amber);
            return actions("H CLOSE");
        }
        if (u.menu()) {
            for(int i=0;i<lengths[u.index()];++i) {
                int y=22+i*23;
                if (i==u.selected) rect(5,y,230,21,mint);
                text(12,y+4,menus[u.index()][i].title,2,i==u.selected?ink:paper);
            }
            actions("W/S MOVE","ENTER SELECT");
        } else switch(u.page) {
        case Page::Meter: {
            const Meter &m=u.hold?u.frozen:u.meter;
            if(m.visible()) std::snprintf(buf,sizeof buf,"%+.0f",double(*m.visible()));
            else std::strcpy(buf,"--");
            text(7,24,buf,u.large?6:5,mint); text(138,28,"DB SNR",2);
            if (u.hold) std::strcpy(buf,"HELD");
            else if (!m.last) std::strcpy(buf,"SEARCHING");
            else if (m.age) std::snprintf(buf,sizeof buf,"AGE %u S",m.age);
            else if (m.relative) std::snprintf(buf,sizeof buf,"REL %+.0f DB",double(*m.relative));
            else std::strcpy(buf,"REL -- DB");
            text(138,51,buf,1,amber);
            rect(10,90,220,1,slate);
            for(unsigned i=0;i<60;i++) if(auto v=m.slot(i)) {
                int pos=90-int(std::clamp(*v,-10.f,10.f)*2);
                rect(9+int(i)*3, pos,2,3,std::abs(*v)>10?fault:mint);
            }
            text(197,72,"+10"); text(197,103,"-10");
            actions(u.hold?"SPACE LIVE":"SPACE HOLD","C COMPARE");
            break;
        }
        case Page::Compare: {
            static constexpr const char* phases[]={"POSITION A","SETTLE A","MEASURE A","MOVE TO B",
                                                    "SETTLE B","MEASURE B","B MINUS A","INCONCLUSIVE"};
            text(8,24,phases[int(u.ab.stage)],2,mint);
            auto delta=u.ab.difference();
            if(delta) std::snprintf(buf,sizeof buf,"%+.1f DB",double(*delta));
            else std::strcpy(buf,"KEEP ANGLE STEADY");
            text(8,47,buf,2);
            for(int i=0;i<2;++i) {
                const Window &w=i?u.ab.b:u.ab.a;
                std::snprintf(buf,sizeof buf,"%c   %u/15 VALID",i?'B':'A',w.valid);
                text(8,76+i*18,buf);
                if(auto v=w.median()) {
                    std::snprintf(buf,sizeof buf,"%+.1f DB",double(*v)); text(145,76+i*18,buf);
                }
            }
            using S=Comparison::Stage;
            auto s=u.ab.stage;
            actions(s==S::Ready||s==S::Move?"ENTER START":s==S::Done||s==S::Invalid?"ENTER REPEAT":"H HELP","DEL CANCEL");
            break;
        }
        case Page::Phone: case Page::Replay: {
            auto &p=u.phone;
            if(p.details) {
                for(unsigned i=p.sent>5?p.sent-5:0,j=0;i<p.sent;i++,j++) {
                    if(rtt[i]<0) std::snprintf(buf,sizeof buf,"%02u   DEADLINE",i+1);
                    else std::snprintf(buf,sizeof buf,"%02u   %d MS",i+1,rtt[i]);
                    text(8,22+18*j,buf,2,rtt[i]<0?amber:paper);
                }
            } else if (!p.sent) {
                text(8,31,"PHONE DEMO",2,mint);
                text(8,72,"SYNTHETIC MESSAGES ONLY");
                text(8,90,"NO NETWORK OR QR",1,amber);
            } else {
                std::snprintf(buf,sizeof buf,"%u/%u",p.replies,p.sent);
                text(8,24,buf,5,mint); text(170,43,"REPLIES");
                std::snprintf(buf,sizeof buf,"%u BYTES   %u MISSED",p.bytes(),p.sent-p.replies);
                text(8,74,buf); text(8,96,p.running?"RUNNING":"COMPLETE",1,amber);
            }
            actions(!p.sent?"ENTER DEMO":p.details?"ENTER SUMMARY":"ENTER LAST 5","DEL STOP");
            break;
        }
        case Page::Study:
            std::snprintf(buf,sizeof buf,"%u/20",u.pairs.verified); text(8,24,buf,5,mint);
            text(166,43,"VERIFIED");
            std::snprintf(buf,sizeof buf,"%u OBSERVED   %u MISSED",u.pairs.observed,u.pairs.misses);
            text(8,73,buf);
            rect(8,91,220,8,slate); rect(8,91,11*u.pairs.counted,8,mint);
            actions(u.pairs.closed?"ENTER REPEAT":"H HELP","DEL STOP");
            break;
        case Page::Web:
            text(8,26,"START WI-FI?",2,mint);
            text(8,54,"ONE PHONE   10 MIN LIMIT");
            text(8,74,"LTE OFF   NO RECORDING");
            text(8,94,"DEL STOPS AND REBOOTS",1,amber);
            actions("ENTER START","DEL CANCEL"); break;
        case Page::Check:
            text(8,27,u.keyboard?"KEYBOARD OK":"KEYBOARD UNKNOWN",2);
            text(8,55,u.imu?"IMU IDENTIFIED":"IMU UNKNOWN");
            text(8,74,"MOTION --   BATTERY --"); text(8,93,"SD NOT MOUNTED",1,amber);
            actions("H HELP"); break;
        case Page::About:
            text(8,31,"POCKETLTE OS",2,mint); text(8,62,"K132-ADV   DEVELOPMENT");
            text(8,82,"AGPL-3.0-OR-LATER"); text(8,99,"GITHUB.COM/MOHITH-DAS/POCKETLTE");
            actions("H HELP"); break;
        default:
            text(8,34,"UNAVAILABLE",2,fault);
            text(8,73,u.page==Page::Lab?"LAB NOT QUALIFIED":u.page==Page::Card?
                "SD NOT MOUNTED":"EXTERNAL PROVIDER REQUIRED");
            text(8,91,"NO RADIO   NO RECORDING"); actions("H HELP"); break;
        }
        if(u.notice) {rect(0,116,240,19,slate); text(8,122,"SD UNAVAILABLE   RAM ONLY",1,amber);}
    }
};
} // namespace pocket
