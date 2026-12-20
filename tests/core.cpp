// SPDX-License-Identifier: AGPL-3.0-or-later
#include "studies/signal.hpp"
#include "studies/pairs.hpp"
#include <cassert>
#include <cstdio>
using namespace pocket;
static Reading reading(float db) { return {db,db-57,Motion::Still,Continuity::Same}; }
int main() {
    Meter m;
    assert(!m.visible());
    for(int i=0;i<65;i++) m.tick(reading(i-64));
    assert(m.slot(0)==-59 && m.slot(59)==0 && m.visible()==0);
    m.tick({}); m.tick({});
    assert(m.visible()==0 && !m.slot(59));
    m.tick({}); assert(!m.visible() && m.age==3);
    m.tick(reading(-8)); assert(m.visible()==-8 && m.age==0 && !m.slot(58));
    m.tick(reading(NAN)); assert(m.age==1);
    auto gap=reading(0); gap.snr_db.reset();
    Comparison c;
    using Stage=Comparison::Stage;
    auto settle=[&] { c.enter(); c.tick(reading(99)); c.tick(reading(99)); };
    settle();
    for(int i=0;i<15;i++) c.tick(i%5==0 ? gap : reading(-5));
    assert(c.stage==Stage::Move && c.a.valid==12 && c.a.median()==-5);
    auto moving=reading(35); moving.motion=Motion::Moving;
    c.tick(moving); settle();
    for(int i=0;i<15;i++) c.tick(reading(-8));
    assert(!c.repeat_advised() && c.difference()==-3);
    settle(); c.tick(moving); assert(c.repeat_advised());
    for(int i=0;i<3;i++) c.tick(gap);
    assert(!c.difference() && c.reason==Comparison::Reason::Outage);
    settle(); c.tick({}); assert(c.reason==Comparison::Reason::Unverified);
    settle();
    for(int i=0;i<15;i++) c.tick(i%4==0 ? gap : reading(0));
    assert(c.reason==Comparison::Reason::Insufficient && c.a.valid==11);
    settle();
    for(int i=0;i<15;i++) c.tick(reading(0));
    auto lost=reading(1); lost.continuity=Continuity::Changed; c.tick(lost);
    assert(c.reason==Comparison::Reason::Changed);
    Pairs p;
    assert(!p.rate());
    for(unsigned i=1;i<=20;i++) assert(p.add(simulated_pair(i)));
    assert(p.observed==20 && p.verified==18 && p.misses==2 && p.rate()==0.9);
    assert(!p.add(simulated_pair(1)) && p.duplicates==1);
    p={};
    for(unsigned i=1;i<=5;i++) p.add({i,true,Result::Unknown,Result::No});
    assert(p.unknown_reference==5 && p.misses==0 && !p.rate());
    p.stop(); assert(!p.add(simulated_pair(6)) && p.pending()==15);
    std::printf("PASS SIM meter, A/B, pairs 18/20. Host sizeof Meter=%zu Comparison=%zu Pairs=%zu bytes\n",
                sizeof(Meter),sizeof(Comparison),sizeof(Pairs));
}
