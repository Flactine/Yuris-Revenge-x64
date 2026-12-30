// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_lifetime.h"

namespace YR::ECS {
// A stamp can reject output, never grant visibility. Fog, disguise and
// house rules are still checked against the current object by its owner.
struct BattleView {
    std::uint64_t world{};
    int player{-1};
    bool observer{}, fullMap{}, debug{};
    bool operator==(const BattleView&) const noexcept = default;
};
// Ground sprites can be retained across ticks and scrolls. The view that
// authorized them must be unchanged, even on the software surface. Consume
// invalidation on the next live pan, never during a menu or a frozen frame.
class GroundAudience {
    BattleView view{};
    bool fog{}, lost{};
public:
    void Invalidate() noexcept { lost = true; }
    bool Begin(BattleView next, bool fogOfWar) noexcept
    {
        const bool changed = lost || next != view || fogOfWar != fog;
        view = next;
        fog = fogOfWar;
        lost = false;
        return changed;
    }
};
inline thread_local GroundAudience groundAudience;
} // namespace YR::ECS
