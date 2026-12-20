// SPDX-License-Identifier: AGPL-3.0-or-later
// Drive the actual SIM view clock, independently serialize each final observation.
#include "ui/controller.hpp"
#include <cstdio>

static bool emit(unsigned seq,const char *fields) {
    char row[384];
    int n=std::snprintf(row,sizeof row,
        R"({"schema":1,"run_id":"sim-phone-01","seq":%u,"t_us":%u,"source":"sim","transport":"wifi","observer":"cardputer",%s})" "\n",
        seq,seq*1000000,fields);
    return n>0 && size_t(n)<sizeof row && std::fwrite(row,1,n,stdout)==size_t(n);
}
int phone_stream() {
    pocket::Controller u;
    u.open(pocket::Page::Phone);
    u.key('\n');
    if (!emit(0,R"("kind":"start","status":"ok","reason":null,"valid":true)")) return 1;
    while (u.phone.running) {
        u.tick();
        unsigned i=u.phone.sent;
        int ms=pocket::rtt[i-1];
        char fields[256], value[12]="null";
        if (ms>=0) std::snprintf(value,sizeof value,"%d",ms);
        int n=std::snprintf(fields,sizeof fields,
            R"("kind":"app_test",%s,"trial_id":%u,"tx_bytes":32,"rx_bytes":%d,"rtt_ms":%s,"deadline_ms":500)",
            ms>=0?R"("status":"ok","reason":null,"valid":true)":R"("status":"timeout","reason":"deadline","valid":false)",
            i,ms>=0?16:0,value);
        if (n<0 || size_t(n)>=sizeof fields || !emit(i,fields)) return 1;
    }
    return !(emit(u.phone.sent+1,R"("kind":"stop","status":"ok","reason":"complete","valid":true)") &&
             std::fflush(stdout)==0);
}
