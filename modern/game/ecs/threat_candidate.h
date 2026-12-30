// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include "techtype.h"

namespace YR::ECS {
// Search inputs only. Never keep object or weapon references across a
// policy call. The native scan decides visit order and resolves ties.
struct CandidateSearch {
    int method;
    unsigned mask;
    int range;

    bool ChecksFire() const noexcept { return !(method & 0x18200); }

    bool MatchesType(int type, const TechnoClass& target) const {
        return (unsigned(type) < 32 && (mask & (1u << type))) ||
            ((mask & 2u) && target.IsStrange());
    }

    // Search distance is truncated before comparison. Aircraft ignore Z,
    // ground targets retain the native X,Z,Y summation order.
    static bool Within(const Coord& from, const Coord& to, bool air, int limit) {
        const double x = double(from.X) - to.X;
        const double y = double(from.Y) - to.Y;
        const double z = double(from.Z) - to.Z;
        const double length = fastmath::sqrt(air ? x*x + y*y : x*x + z*z + y*y);
        return length < double(limit) + 1.0;
    }

    template<class BlockedGuard>
    bool InBounds(const TechnoClass& actor, const TechnoClass& target, int slot,
                  BlockedGuard blockedGuard) const {
        if (range < 0) return true;
        if (!range && actor.Is_Weapon_Equipped()) return actor.In_Range(const_cast<TechnoClass*>(&target), slot);
        const bool air = target.In_Air();
        const auto from = actor.Center_Coord();
        const auto to = target.Center_Coord();
        if (!Within(from, to, air, range ? range : actor.TClass->ThreatRange)) return false;
        // GuardRange bounds the search. Only a stationary infantry guard
        // needs the separate native weapon check here.
        return !range || !blockedGuard() || actor.In_Range(const_cast<TechnoClass*>(&target), slot);
    }
};
}
