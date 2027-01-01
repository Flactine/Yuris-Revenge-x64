// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>

class AudioIDXData;

namespace YR::BattleAssets {
inline constexpr size_t MiB = 1024 * 1024;

struct Counts {
    size_t bytes{};
    unsigned loaded{}, resident{}, skipped{}, failed{};
};

// Only additional resident file payloads count against this per-load allowance.
constexpr size_t Allowance(size_t available, int maxMiB) noexcept
{
    if (available <= 512 * MiB) return 0;
    const auto safe = available > 1024 * MiB ? available / 2 : available - 512 * MiB;
    return maxMiB > 0 && size_t(maxMiB) * MiB < safe ? size_t(maxMiB) * MiB : safe;
}

struct Budget {
    size_t remaining;
    size_t sinceCheck{};
    bool Fits(size_t bytes) noexcept;
    void Charge(size_t bytes, Counts& count) noexcept
    {
        remaining -= bytes;
        sinceCheck += bytes;
        count.bytes += bytes;
        ++count.loaded;
    }
};

void WarmShapes(Budget& budget, Counts& count) noexcept;
void WarmSounds(AudioIDXData& bank, Budget& budget, Counts& packed, Counts& loose) noexcept;
void ReleaseSounds(AudioIDXData& bank) noexcept;
void Prepare();
void Clear() noexcept;
}

#if defined(YR_X64_DX11)
namespace YR::Display {
void WarmBuildingDepth(BattleAssets::Budget& budget, BattleAssets::Counts& count) noexcept;
}
#endif
