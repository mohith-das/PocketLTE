// SPDX-License-Identifier: AGPL-3.0-or-later
#include "studies/supervisor.hpp"
#include <cassert>
#include <cstdio>
using namespace pocket::simulation;
int main() {
    using S=Supervisor::State;
    Checks ok{true,true,true,true,true};
    for (unsigned mask=0;mask<32;mask++) {
        Checks c{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16)};
        Supervisor s;
        s.operator_start(ok,0,10); assert(s.state()==S::Off);
        s.begin(); s.inspect(c,1);
        assert(s.state()==(mask==31?S::Ready:S::Check));
        s.inspect(ok,2); assert(s.state()==S::Ready);
        s.operator_start(ok,3,10); assert(s.state()==S::Active);
        s.inspect(c,4); assert(s.state()==(mask==31?S::Active:S::Fault));
        s.inspect(ok,13); assert(s.state()==S::Fault);
        s.stop(); s.begin(); s.operator_start(ok,14,10); assert(s.state()==S::Fault);
    }
    for (int i=0;i<5;++i) {
        Supervisor s;
        s.begin(); s.inspect(ok,5);
        if(i==0) s.operator_start({},6,10);
        if(i==1) s.operator_start(ok,6,0);
        if(i==2) s.operator_start(ok,UINT64_MAX,10);
        if(i==3) s.inspect(ok,4);
        if(i==4) {
            s.operator_start(ok,6,10); s.stop(); s.begin(); s.operator_start(ok,7,10);
        }
        assert(s.state()==(i==4?S::Stopped:S::Fault));
    }
    using R=External::Request;
    External e;
    e.test_request(1,10); assert(e.request==R::None);
    e={true,true,true,true}; e.test_request(1,10);
    auto a=e,b=e;
    a.cancel(); a.update(10); assert(a.request==R::Cancelled);
    b.core=false; b.update(2); assert(b.request==R::Revoked);
    e.update(10); assert(e.request==R::Expired);
    std::puts("PASS SIM 32 preflight and fault combinations, stop, expiry, external mock");
}
