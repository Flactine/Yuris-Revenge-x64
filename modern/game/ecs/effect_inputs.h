// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "always.h"
#include "techno.h"
#include "house.h"
#include "techtype.h"
#include "game/extensions/attach_effect.h"

namespace YR::ECS {
// Derived component owned by one recipient. The effect list and its source
// channels remain authoritative. No object pointers or serialized fields.
struct EffectInputs {
    uint64_t rules{};
    int ammo{}, strength{}, maximum{};
    bool offline{};

    // Private bits in the recipient watch mask, never DLL rule flags.
    static constexpr uint32_t AlwaysPoll = 1u << 25;
    static constexpr uint32_t TargetRange = 1u << 26;
    static constexpr uint32_t Conditional = TargetRange | YR_AE_DRAIN | YR_AE_SELL;

    // Necessary conditions only. Once a condition is possible, evaluate the
    // real rule on the committed pass, including archive target and distance.
    static bool MayDiscard(const TechnoClass& u, uint32_t watch) {
        return ((watch & YR_AE_DRAIN) && u.DrainingMe) ||
            ((watch & TargetRange) && u.TarCom) ||
            ((watch & YR_AE_SELL) && u.CurrentMission == MISSION_DECONSTRUCTION &&
                u.Fetch_RTTI() == RTTI_BUILDING);
    }

    static bool Offline(const TechnoClass& u) {
        return u.Deactivated || u.IsUnderEMP() ||
            (u.Fetch_RTTI() == RTTI_BUILDING && !u.IsPowerOnline());
    }

    bool Changed(const TechnoClass& u, uint32_t watch, bool powered) const {
        if ((watch & YR_AE_AMMO) && ammo != u.Ammo) return true;
        if ((watch & YR_AE_HEALTH) && (strength != u.Strength ||
            maximum != (u.TClass ? u.TClass->MaxStrength : 0))) return true;
        return powered && offline != Offline(u);
    }
};
} // namespace YR::ECS
