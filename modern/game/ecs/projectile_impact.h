// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include <climits>
#include <cmath>
#include <cstdint>

namespace YR::ECS {
// One detonation. Keep credit separate from the firer: an explicit null
// attribution is valid and must survive callbacks that remove the firer.
struct ProjectileImpact {
    enum class Path { Area, Direct, Occupant, Interrupted };
    Path path;
    int reach;

    static int Damage(int multiplier, int strength) {
        const auto scaled = (std::int64_t(multiplier) * strength) >> 8;
        return scaled > INT_MAX ? INT_MAX : scaled < INT_MIN ? INT_MIN : int(scaled);
    }

    static int OccupantDamage(int damage, double multiplier, bool fatal, int health) {
        if (fatal) return health;
        const double scaled = double(damage) * multiplier;
        // The native garrison path has a symmetric limit, unlike Damage.
        return scaled >= INT_MAX ? INT_MAX : scaled <= -INT_MAX ? -INT_MAX :
            std::isfinite(scaled) ? int(scaled) : 0;
    }

    // A direct miss is final. Do not roll trench penetration or run an
    // area explosion after selecting a direct hit (including reach zero).
    template<class Runtime>
    static ProjectileImpact Select(Runtime& runtime, int damage) {
        if (runtime.attribute && !runtime.Attribute()) return {Path::Interrupted,-1};
        if (runtime.notify && !runtime.Notify(damage)) return {Path::Interrupted,-1};
        if (damage && runtime.policy) {
            const int reach = runtime.DirectReach(damage);
            if (!runtime.Live()) return {Path::Interrupted,-1};
            if (reach >= 0) return {Path::Direct,reach};
        }
        if (runtime.HitOccupant(damage)) return {Path::Occupant,-1};
        return {Path::Area,-1};
    }
};

// A single-target impact never holds a candidate list. Match registrations
// before reading the old addresses after a reentrant extension operation.
template<class Identity>
struct ImpactParticipants {
    Identity receiver, attacker;

    template<class Object, class Source>
    ImpactParticipants(Object* target, Source* source) : receiver(target), attacker(source) {}

    template<class Object, class Source>
    bool Refresh(Object* target, Source*& source) const {
        if (source && (!attacker.Matches(source) || !source->IsActive)) source = nullptr;
        return target && receiver.Matches(target) && target->IsActive && target->IsDown &&
            !target->IsInLimbo && target->Strength > 0;
    }
};

struct ImpactDirection {
    double x,y;
    template<class Velocity>
    static ImpactDirection Read(bool instant, const Coord& from, const Coord& aim, const Velocity& speed) {
        if (instant) return {double(aim.X)-from.X,double(aim.Y)-from.Y};
        return {speed.X,speed.Y};
    }

    static bool Contact(const Coord& at, const Coord& center) {
        return at.As_Cell()==center.As_Cell() || at.Distance_To(center)<=64;
    }
};
}
