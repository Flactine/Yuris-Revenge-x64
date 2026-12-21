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

    static bool Offline(const TechnoClass& u) {
        return u.Deactivated || u.IsUnderEMP() || (u.House && u.House->Power < u.House->Drain) ||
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
