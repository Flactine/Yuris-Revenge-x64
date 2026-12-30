// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"

namespace YR::ECS {
// Only the game thread compares effective views, inside Replay::RenderScope.
// Workers observe the existing publication generation, never a native house.
// Camera movement and simulation ticks are deliberately absent from the key.
class ViewTransition {
    BattleView prior{};
    int house{};
    bool fog{};
public:
    bool Observe(BattleView current, int houseID, bool fogEnabled) noexcept {
        const bool changed = prior.world &&
            (prior != current || house != houseID || fog != fogEnabled);
        // A load/seek has already revoked the old submissions. Changing
        // perspective within the same world needs the same revocation once.
        if (changed && prior.world == current.world) {
            RetireWorldViews();
            current.world = WorldLifetime();
        }
        prior = current;
        house = houseID;
        fog = fogEnabled;
        return changed;
    }
};
} // namespace YR::ECS
