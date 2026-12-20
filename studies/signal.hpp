// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace pocket {
enum class Motion { Unknown, Still, Moving };
enum class Continuity { Unknown, Same, Changed };
struct Reading {
    std::optional<float> snr_db, relative_db;
    Motion motion = Motion::Unknown;
    Continuity continuity = Continuity::Unknown;
    bool usable() const { return snr_db && std::isfinite(*snr_db); }
};

// Each call represents one scheduled second, including missed deadlines.
struct Meter {
    std::array<std::optional<float>,60> history{};
    unsigned next = 0, age = 0;
    std::optional<float> last, relative;
    void tick(const Reading& r) {
        history[next] = r.usable() ? r.snr_db : std::nullopt;
        next = (next + 1) % history.size();
        if (r.usable()) {
            age = 0;
            last = r.snr_db;
            relative = r.relative_db && std::isfinite(*r.relative_db) ? r.relative_db : std::nullopt;
        } else if (age < UINT32_MAX) ++age;
    }
    std::optional<float> visible() const { return age < 3 ? last : std::nullopt; }
    std::optional<float> slot(unsigned i) const { return history[(next+i)%history.size()]; }
};

struct Window {
    std::array<Reading,15> slots{};
    unsigned used = 0, valid = 0;
    bool disturbed = false, motion_unknown = false;
    void append(const Reading& sample) {
        if (used == slots.size()) return;
        slots[used++] = sample;
        valid += sample.usable();
        disturbed |= sample.motion == Motion::Moving;
        motion_unknown |= sample.motion == Motion::Unknown;
    }
    std::optional<float> median() const {
        if (used != slots.size() || valid < 12) return {};
        std::array<float,15> values{};
        unsigned n = 0;
        for (const auto& r: slots) if (r.usable()) values[n++] = *r.snr_db;
        std::sort(values.begin(), values.begin()+n);
        return (values[(n-1)/2] + values[n/2]) * 0.5f;
    }
};

struct Comparison {
    enum class Stage { Ready, SettleA, A, Move, SettleB, B, Done, Invalid };
    enum class Reason { None, Unverified, Changed, Outage, Insufficient, Cancelled };
    Stage stage = Stage::Ready;
    Reason reason = Reason::None;
    Window a, b;
    unsigned settling = 0, gap = 0;
    static constexpr unsigned settle_s = 2;
    void enter() {
        if (stage == Stage::Done || stage == Stage::Invalid) *this = {};
        if (stage == Stage::Ready || stage == Stage::Move) {
            stage = stage == Stage::Ready ? Stage::SettleA : Stage::SettleB;
            settling = settle_s;
        }
    }
    void invalidate(Reason why) { stage = Stage::Invalid; reason = why; }
    void tick(const Reading& r) {
        if (stage == Stage::Done || stage == Stage::Invalid || stage == Stage::Ready) return;
        // Continuity is checked even during the unscored move.
        if (r.continuity != Continuity::Same)
            return invalidate(r.continuity == Continuity::Changed ? Reason::Changed : Reason::Unverified);
        gap = r.usable() ? 0 : gap+1;
        if (gap >= 3) return invalidate(Reason::Outage);
        if (stage == Stage::Move) return;
        if (settling) {
            if (--settling == 0) stage = stage == Stage::SettleA ? Stage::A : Stage::B;
            return;
        }
        auto& w = stage == Stage::A ? a : b;
        w.append(r);
        if (w.used != 15) return;
        if (w.valid < 12) return invalidate(Reason::Insufficient);
        stage = stage == Stage::A ? Stage::Move : Stage::Done;
    }
    bool repeat_advised() const { return a.disturbed || b.disturbed; }
    std::optional<float> difference() const {
        if (stage != Stage::Done) return {};
        return *b.median() - *a.median();
    }
};
} // namespace pocket
