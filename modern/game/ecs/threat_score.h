// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "builtype.h"
#include "rules.h"

namespace YR::ECS {
// Snapshot before either side selects a weapon. Policy callbacks can run
// between each contribution; keep the native double addition order.
struct ThreatRating {
    double outgoing, incoming, special, strength, distance;
    double total = 0.0;

    static ThreatRating ForType(const TechnoTypeClass& type) noexcept {
        return {type.MyEffectivenessCoefficient, type.TargetEffectivenessCoefficient,
            type.TargetSpecialThreatCoefficient, type.TargetStrengthCoefficient,
            type.TargetDistanceCoefficient};
    }
    static ThreatRating ForRules(const RulesClass& rules) noexcept {
        return {rules.DumbMyEffectivenessCoefficient, rules.DumbTargetEffectivenessCoefficient,
            rules.DumbTargetSpecialThreatCoefficient, rules.DumbTargetStrengthCoefficient,
            rules.DumbTargetDistanceCoefficient};
    }
    void Reverse(bool attackingMe, double versus) noexcept {
        total = (attackingMe ? -incoming : incoming) * versus;
    }
    void Special(double value) noexcept { total += special * value; }
    void Enemy(double bonus) noexcept { total += bonus; }
    void Forward(double versus) noexcept { total += outgoing * versus; }
    void Health(double ratio) noexcept { total += ratio * strength; }

    // The explicit origin path historically uses raw leptons for distance.
    // Both paths truncate the weapon range to cells before subtraction.
    double Finish(int separation, int reach, bool explicitOrigin) const noexcept {
        const int dist = explicitOrigin ? separation : separation / CELL_LEPTON;
        const int beyond = dist - reach / CELL_LEPTON;
        return (total + (beyond > 0 ? beyond : 0) * distance) + 100000.0;
    }
};

// Integer priority is applied after the real-valued SDK bonus. Keep the
// original 32-bit low bits without relying on signed overflow for mod values.
struct ThreatPriority {
    static constexpr int Occupants = 0x8000;
    static constexpr int Engineer = 0x10000;

    static int Health(int value, int estimated, int maximum) noexcept {
        if (estimated <= 0) return value / 2;
        return estimated <= maximum / 2 ? int(unsigned(value) * 2u) : value;
    }

    // A zero can still gain points from a later clause. A veto stops the
    // search for this candidate immediately, preserving its partial score.
    static bool Structure(int& value, int method, const BuildingTypeClass* type) noexcept {
        if ((method & THREAT_POWER) && type)
            value = type->Power > 0 ? int(unsigned(value) + unsigned(type->Power) * 1000u) : 0;
        if (method & Occupants) {
            if (!type || type->MaxNumberOccupants <= 0) return false;
            value = int(unsigned(value) + unsigned(type->MaxNumberOccupants) * 1000u);
        }
        if (method & Engineer) {
            if (!type || !type->NeedsEngineer) return false;
            value = int(unsigned(value) + 1000u);
        }
        if ((method & THREAT_FACTORIES) && type && type->ToBuild == RTTI_NONE) value = 0;
        return true;
    }

    static int Area(int value, double modifier) noexcept {
        if (modifier != 1.0) value = int(modifier * value);
        return value < 0 ? 1 : value;
    }
};

// Track indices only, while the tracked target lists are stable. A fresh
// candidate with a nonpositive score still prevents the round from resetting.
struct DistributedChoice {
    int overall = -1, fresh = -1;
    int overallScore = 0, freshScore = 0;
    bool hasFresh = false;

    template<class Target, class History>
    void Consider(int index, int value, Target* target, const History& past) noexcept {
        if (hasFresh && value <= freshScore) return;
        if (!hasFresh && value > overallScore) {
            overall = index;
            overallScore = value;
        }
        // Membership checks end at the first match. Once a new target
        // exists, only a strictly higher score could change the winner.
        for (int i = 0; i < past.Count(); ++i)
            if (target == past[i]) return;
        hasFresh = true;
        if (value > freshScore) {
            fresh = index;
            freshScore = value;
        }
    }
    int Pick() const noexcept { return hasFresh ? fresh : overall; }
};
}
