// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_pacing.h"

namespace YR::Timing {

// QPC dates are on the presentation grid. The fraction is measured in
// the enclosing simulation step, not in refresh intervals or game frames.
struct RenderPoint {
    long long date{};
    float fraction{};
};

class RenderInterval {
    friend class RenderClock;
    long long origin{}, end{}, hz{}, margin{};
    int rate{}, phase{}, limit{}, slot{1};

    long long Date() const noexcept
    {
        const auto denominator = 1000LL * rate;
        return origin + (hz * (1000LL * slot - phase) + denominator / 2) / denominator;
    }
public:
    explicit operator bool() const noexcept { return slot < limit; }
    long long Margin() const noexcept { return margin; }

    // Skip missed refreshes arithmetically. Rendering several samples in
    // succession to repay a stall would only make the next tick later.
    RenderPoint Next(long long now) noexcept
    {
        if (slot >= limit || now < origin || now >= end - margin) return {};
        const auto earliest = now + margin;
        if (Date() < earliest) {
            const auto n = (earliest - origin) * rate * 1000LL + phase * hz;
            slot = int((n + 1000 * hz - 1) / (1000 * hz));
            if (slot >= limit) return {};
        }
        const auto date = Date();
        ++slot;
        if (date >= end - margin) return {};
        return {date, float(double(date - origin) / double(end - origin))};
    }
    bool Timely(RenderPoint point, long long wake) const noexcept
    {
        return rate && point.date > origin && wake >= point.date && wake < end - margin &&
            wake - point.date <= hz / (2 * rate);
    }
};

// One render slot is already supplied by each native draw. Put the
// remaining slots on a rational refresh grid, centered on the closest
// native sample. Carry the fractional phase across logic steps. Example:
// 16 ms * 2 at 120 Hz yields 3.84 slots, never four on every step.
class RenderClock {
    std::uint64_t generation{};
    unsigned frame{}, delay{}, rate{};
    long long lastDue{}, frequency{};
    int phase{};

public:
    static constexpr unsigned MaximumHz = 1000;

    void Reset() noexcept { *this = {}; }

    RenderInterval Begin(LocalFrame tick, long long hz, unsigned requested) noexcept
    {
        RenderInterval result{};
        if (!requested || requested > MaximumHz || !tick.delay || tick.delay > 6 ||
            tick.mode != PacingMode::Deadline || hz < 1000 || hz > 10'000'000'000LL) {
            Reset();
            return {};
        }
        const auto duration = (hz * (16 * tick.delay) + 500) / 1000;
        if (tick.due < duration || 16 * tick.delay * requested <= 1000) {
            Reset();
            return {};
        }
        result.end = tick.due;
        result.origin = tick.due - duration;
        result.hz = hz;
        result.margin = (hz + 999) / 1000; // Keep the last millisecond for the logic deadline.
        result.rate = int(requested);
        if (tick.restarted || tick.generation != generation || tick.frame != frame + 1 ||
            requested != rate || tick.delay != delay || hz != frequency || lastDue != result.origin)
            phase = 0;
        result.phase = phase;
        const int span = phase + int(requested * 16 * tick.delay);
        result.limit = (span + 500) / 1000;
        phase = span - 1000 * result.limit;
        generation = tick.generation;
        frame = tick.frame;
        delay = tick.delay;
        rate = requested;
        lastDue = tick.due;
        frequency = hz;
        return result;
    }
};
} // namespace YR::Timing
