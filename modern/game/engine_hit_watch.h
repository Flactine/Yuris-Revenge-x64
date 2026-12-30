// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_combat.h"

namespace YR::Common::Combat::Engine {
// A projectile can outlive its owner. Retain such a source if it was
// already dying on entry, but never pass a newly killed or transferred
// attacker to a subsequent counter, retaliation or after-hit trigger.
struct HitSource {
    Identity identity;
    HouseClass* owner;
    bool live;
    static bool Live(const TechnoClass& unit) {
        return unit.IsActive && unit.Strength>0 && !unit.DestructionSettled;
    }
    explicit HitSource(TechnoClass* source=nullptr)
        : identity(source),owner(source ? source->House : nullptr),live(source && Live(*source)) {}

    // Called only after identity validation. A transfer cancels the unit's
    // rewards. Preserve the original house, unless a killer was specified.
    static void RevokeTransfer(TechnoClass*& source,HouseClass* original,HouseClass** credit) {
        if (!source || source->House==original) return;
        if (credit && !*credit) *credit=original;
        source=nullptr;
    }
    void Refresh(TechnoClass*& source,const ObjectClass& victim,HouseClass** credit=nullptr) const {
        if (!source) return;
        if (!identity.Matches(source)) {
            source=nullptr;
            return;
        }
        RevokeTransfer(source,owner,credit);
        if (source && source!=&victim && live && !Live(*source)) source=nullptr;
    }
};

// Scope this to one synchronous callback chain. Plain hits without a tag
// or lethal dispatch do not start a watch.
struct HitWatch {
    Identity target{};
    HitSource attacker{};
    void Start(const ObjectClass& victim,TechnoClass* source) {
        target=Identity(&victim);
        attacker=HitSource(source);
    }
    bool Resume(const ObjectClass& victim,TechnoClass*& source,HouseClass** credit=nullptr) const {
        if (!target.Matches(&victim) || !victim.IsActive) return false;
        attacker.Refresh(source,victim,credit);
        return true;
    }
};
}
