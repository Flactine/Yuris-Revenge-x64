// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/render_api.h"
#include "game/seasonal_stamp.h"
#include <vector>
#include <algorithm>
#include <memory>

namespace YR::Display {
// Presentation thread state on the simulation thread. No per-object polling
// or accumulated floating point deltas. Both endpoints are exclusive sums.
struct SeasonalClock {
    static constexpr unsigned Native = 64;
    std::uint64_t owner{};
    std::uint64_t full{};
    using Curve = std::vector<std::uint32_t>;
    Curve prefix;
    // Changes made during a match only affect future precipitation. Store
    // transitions once per weather change and share equal curves across them.
    struct Period {
        std::uint32_t until;
        std::uint64_t total;
        std::shared_ptr<const Curve> curve;
    };
    std::vector<Period> previous;
    void ResetHistory() noexcept { previous.clear(); }

    bool Configure(const YR_SeasonalRenderPassV1& d) {
        if (!d.rates || !d.period || d.period > YR_RENDER_MAX_SEASON_TICKS || !d.full_ticks) return false;
        prefix.resize(d.period + 1);
        prefix[0] = 0;
        for (unsigned i = 0; i < d.period; ++i) prefix[i+1] = prefix[i] + d.rates[i];
        full = 255ull * d.full_ticks;
        return prefix.back() != 0;
    }
    static std::uint64_t Integral(const Curve& curve, std::uint32_t tick) noexcept {
        if (curve.empty()) return 0;
        const auto period = std::uint32_t(curve.size() - 1);
        return std::uint64_t(tick / period) * curve.back() + curve[tick % period];
    }
    std::uint64_t Sum(std::uint32_t tick) const noexcept {
        if (previous.empty()) return Integral(prefix,tick);
        const auto at = std::upper_bound(previous.begin(),previous.end(),tick,
            [](std::uint32_t t, const Period& p) { return t < p.until; });
        const auto& curve = at == previous.end() ? prefix : *at->curve;
        const auto total = Integral(curve,tick);
        if (at == previous.begin()) return total;
        const auto& prior = at[-1];
        return prior.total + (total - Integral(curve,prior.until));
    }
    void ContinueFrom(const SeasonalClock& old, std::uint32_t tick) {
        previous = old.previous;
        // Multiple changes while paused must leave only the final selection.
        while (!previous.empty() && previous.back().until >= tick) previous.pop_back();
        if (!tick) return;
        const auto index = previous.size();
        const auto& prior = index < old.previous.size() ? *old.previous[index].curve : old.prefix;
        if (prior == prefix) return;
        std::shared_ptr<const Curve> saved;
        for (auto i=old.previous.rbegin();i!=old.previous.rend();++i)
            if (*i->curve==prior) { saved=i->curve; break; }
        if (!saved) saved=std::make_shared<Curve>(prior);
        previous.push_back({tick,old.Sum(tick),std::move(saved)});
    }
    unsigned Stage(const CompletionStamp& stamp, std::uint32_t tick, bool constructing = false) const noexcept {
        if (!owner || !stamp.Tagged()) return Native;
        const auto first = stamp.Tick();
        if (first == UINT32_MAX) return constructing ? 0 : Native;
        if (first > tick) return Native;
        const auto amount = Sum(tick) - Sum(first);
        return amount >= full ? Native : unsigned(amount * Native / full);
    }
};
inline thread_local SeasonalClock seasonalClock;
}
