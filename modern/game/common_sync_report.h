// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstdio>

namespace YR::Common::SyncReport {
// Keep only values already sampled for this tick. Writing an old report
// must never call a provider, touch live objects or advance the RNG.
struct Sample {
    std::uint64_t generation{}, manifest{}, configuration{};
    int frame = -1;
    unsigned modules{}, variables{}, crc{};
    int random{};

    bool Matches(std::uint64_t current, int tick) const noexcept {
        return tick >= 0 && generation == current && tick == frame;
    }
    bool Format(char* dest, std::size_t capacity, std::uint64_t current, int tick) const noexcept {
        if (!dest || !capacity) return false;
        dest[0] = 0;
        if (!Matches(current, tick)) return false;
        const int n = std::snprintf(dest, capacity,
            "YRpp frame=%d manifest=%016llx configuration=%016llx modules=%08x variables=%08x crc=%08x\n",
            frame, static_cast<unsigned long long>(manifest), static_cast<unsigned long long>(configuration),
            modules, variables, crc);
        if (n > 0 && static_cast<std::size_t>(n) < capacity) return true;
        dest[0] = 0;
        return false;
    }
};
// Normal diagnostics need just the latest tick. Debug retains parallel
// samples for the native 256 history slots. No allocation or per-tick scan.
inline Sample latest;
inline Sample history[256];
}
