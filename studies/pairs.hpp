// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <optional>
namespace pocket {
enum class Result { Unknown, Yes, No };
struct Trial {
    unsigned id;
    bool accepted;
    Result observed, received;
};
struct Pairs {
    static constexpr unsigned scheduled = 20;
    std::array<bool,scheduled> seen{};
    unsigned counted=0, accepted=0, observed=0, verified=0, misses=0, unknown_rx=0,
             unknown_reference=0, unobserved=0, duplicates=0;
    bool closed=false;
    bool add(Trial t) {
        if (closed || t.id<1 || t.id>scheduled) return false;
        if (seen[t.id-1]) { ++duplicates; return false; }
        seen[t.id-1]=true;
        ++counted;
        accepted+=t.accepted;
        if (t.observed==Result::Unknown) ++unknown_reference;
        else if (t.observed==Result::No) ++unobserved;
        else {
            ++observed;
            if (t.received==Result::Yes) ++verified;
            else if (t.received==Result::No) ++misses;
            else ++unknown_rx;
        }
        return true;
    }
    void stop() { closed=true; }
    unsigned pending() const { return scheduled-counted; }
    std::optional<double> rate() const {
        if (!observed) return {};
        return static_cast<double>(verified)/observed;
    }
};
inline Trial simulated_pair(unsigned id) {
    return {id,true,Result::Yes,(id==6 || id==14) ? Result::No : Result::Yes};
}
} // namespace pocket
