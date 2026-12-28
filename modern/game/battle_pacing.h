// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace YR::Timing {

enum class PacingMode : unsigned { Inactive, Original, Deadline, Fallback };

struct LocalFrame {
    long long due{};
    std::uint64_t generation{};
    unsigned frame{}, delay{};
    PacingMode mode{};
    bool restarted{};
};

// The source clock in stimer.cpp advances every 16 ms. Keep the actual
// game-speed steps including an extension's local delay, not the HUD label.
// Only consecutive completed ticks can carry a phase into the next tick.
class BattleSchedule {
    LocalFrame previous{};

public:
    void Reset() noexcept { previous = {}; }

    LocalFrame Begin(long long now, long long hz, std::uint64_t generation, unsigned frame, unsigned delay,
        PacingMode mode) noexcept
    {
        const auto last = previous;
        Reset(); // A held tick or any early return must break the chain.
        if (!delay || delay > 6 || mode == PacingMode::Inactive || hz < 1000 || hz > 10'000'000'000LL)
            return {};

        const auto period = (hz * (16 * delay) + 500) / 1000;
        // Absorb small wake-up jitter, never accumulate catch-up debt after
        // slow frames, debugger stops, scenario changes or speed changes.
        const bool follow = mode == PacingMode::Deadline && last.due && last.frame + 1 == frame &&
            last.generation == generation && last.delay == delay && now >= last.due && now - last.due <= hz / 500;
        return {(follow ? last.due : now) + period, generation, frame, delay, mode,
            mode == PacingMode::Deadline && !follow};
    }

    void Complete(const LocalFrame& tick, long long before, long long wake) noexcept
    {
        if (tick.mode == PacingMode::Deadline && before < tick.due && wake >= tick.due)
            previous = tick;
        else Reset();
    }
};

struct PacingSample {
    LocalFrame tick{};
    long long before{}, wake{};
    unsigned waits{};
};

} // namespace YR::Timing

namespace FrameCost {
void RecordPacing(const YR::Timing::PacingSample& sample) noexcept;
}
