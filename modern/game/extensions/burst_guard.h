// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_combat.h"

namespace GameExtensions::Obs {
// The native shot may synchronously remove, capture or hide its target.
// Cell orders have no object and keep their own coordinate semantics.
struct BurstTarget {
    const ObjectClass* object;
    YR::Common::Combat::Engine::Identity identity;
    const HouseClass* owner;
    explicit BurstTarget(const ObjectClass* aim)
        : object(aim),identity(aim),owner(Owner()) {}
    const HouseClass* Owner() const {
        return object && object->Is_Techno() ? static_cast<const TechnoClass*>(object)->House : nullptr;
    }
    bool Live() const {
        return !object || (identity.Matches(object) && object->IsActive && !object->IsInLimbo &&
            (!object->Is_Techno() || (object->Strength>0 && Owner()==owner)));
    }
};
// Immediate impacts retire the projectile before Fire_At returns. Isolate
// the existing launch stamp for one attempt, including same-frame retries.
// Only finish on the same live shooter after synchronous impact callbacks.
struct ShotAttempt {
    const bool prior;
    explicit ShotAttempt(TechnoClass& unit):prior(unit.LastFireBulletFrame==Frame) {
        if (prior) unit.LastFireBulletFrame=-100;
    }
    bool Finish(TechnoClass& unit,bool returned) const {
        const bool launched=returned || unit.LastFireBulletFrame==Frame;
        if (prior) unit.LastFireBulletFrame=Frame;
        return launched;
    }
};
inline int ShotReceipt(bool assigned,bool bullet,int rate,int delay) {
    if (!assigned && !bullet) return 0;
    const int frames=assigned ? rate : delay;
    return frames<0 ? 1 : frames==INT_MAX ? INT_MAX : frames+1;
}
}
