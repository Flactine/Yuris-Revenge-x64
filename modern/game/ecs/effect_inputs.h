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
    uint32_t conditions{};

    // Private bits in the recipient watch mask, never DLL rule flags.
    static constexpr uint32_t AlwaysPoll = 1u << 25;
    static constexpr uint32_t TargetRange = 1u << 26;
    static constexpr uint32_t Conditional = TargetRange | YR_AE_DRAIN | YR_AE_SELL;

    // Preview needs both edges. Selling and unpacking share a subscription
    // but the same mission can hide a change of the archive target.
    static uint32_t Conditions(const TechnoClass& u, uint32_t watch) {
        uint32_t state=0;
        if ((watch & YR_AE_DRAIN) && u.DrainingMe) state|=YR_AE_DRAIN;
        if ((watch & YR_AE_SELL) && u.Fetch_RTTI()==RTTI_BUILDING &&
            u.CurrentMission==MISSION_DECONSTRUCTION)
            state|=u.ArchiveTarget ? uint32_t(YR_AE_UNDEPLOYING) : uint32_t(YR_AE_SELL);
        return state;
    }

    static bool MayDiscard(const TechnoClass& u, uint32_t watch) {
        return Conditions(u,watch) || ((watch & TargetRange) && u.TarCom);
    }

    static bool Offline(const TechnoClass& u) {
        return u.Deactivated || u.IsUnderEMP() ||
            (u.Fetch_RTTI() == RTTI_BUILDING && !u.IsPowerOnline());
    }

    bool Changed(const TechnoClass& u, uint32_t watch, bool powered) const {
        if (conditions!=Conditions(u,watch)) return true;
        if ((watch & YR_AE_AMMO) && ammo != u.Ammo) return true;
        if ((watch & YR_AE_HEALTH) && (strength != u.Strength ||
            maximum != (u.TClass ? u.TClass->MaxStrength : 0))) return true;
        return powered && offline != Offline(u);
    }
};
} // namespace YR::ECS
