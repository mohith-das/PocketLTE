// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
namespace pocket::simulation {
// Model only. No drivers, output bindings, credential handling or event deserializer.
struct Checks {
    bool fixture=false, cutoff=false, supervisor=false, reference=false, recording=false;
    bool complete() const {
        return fixture && cutoff && supervisor && reference && recording;
    }
};
class Supervisor {
public:
    enum class State { Off, Check, Ready, Active, Stopped, Fault };
    State state() const { return mode; }
    void begin() {
        if (mode==State::Off) mode=State::Check;
    }
    void inspect(Checks checks, uint64_t now) {
        if (mode==State::Check && checks.complete()) mode=State::Ready;
        if (mode!=State::Active && mode!=State::Ready) return;
        if (!checks.complete() || now<last || (mode==State::Active && now>=deadline))
            mode=State::Fault;
        last=now;
    }
    void operator_start(Checks checks, uint64_t now, uint64_t duration) {
        if (mode!=State::Ready) return;
        inspect(checks,now);
        if (mode!=State::Ready) return;
        if (!duration || duration>UINT64_MAX-now) {
            mode=State::Fault;
            return;
        }
        deadline=now+duration;
        mode=State::Active;
    }
    void stop() {
        if (mode!=State::Off && mode!=State::Fault) mode=State::Stopped;
    }
private:
    State mode=State::Off;
    uint64_t last=0,deadline=0;
};

struct External {
    bool cell=false,core=false,endpoint=false,provider=false;
    enum class Request { None, Pending, Expired, Cancelled, Revoked };
    Request request=Request::None;
    uint64_t expires=0;
    bool available() const { return cell && core && endpoint && provider; }
    void test_request(uint64_t now,uint64_t until) {
        if (available() && request==Request::None && until>now) {
            request=Request::Pending;
            expires=until;
        }
    }
    void update(uint64_t now) {
        if (request!=Request::Pending) return;
        if (!available()) request=Request::Revoked;
        else if (now>=expires) request=Request::Expired;
    }
    void cancel() { if (request==Request::Pending) request=Request::Cancelled; }
};
}
