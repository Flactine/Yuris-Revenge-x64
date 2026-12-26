// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "directional_armor.h"
#include "service_lookup.h"
#include "rules_session.h"
class WeaponTypeClass;
class WarheadTypeClass;
class TechnoClass;
class ObjectClass;

namespace GameExtensions::Directional {
inline const YR_DirectionalArmorV1* Service()
{
    const auto* api=Lookup<YR_DirectionalArmorV1>(YR_DIRECTIONAL_ARMOR_SERVICE,1);
    return api && api->begin && api->vehicle && api->warhead && api->directional && api->damage ? api : nullptr;
}
struct Shot {
    const WeaponTypeClass* weapon{};
    int incoming{-1};
    bool reflected{};
    int attacker{}; // direct weapon owner at the synchronous impact boundary
    bool intercepted{};
    double firepower=-1.; // shot-time multiplier; negative means no projectile snapshot
    // Synchronous deferred critical impact art. Native slots only, never a
    // provider pointer. This Shot is stack state, not saved object layout.
    static constexpr unsigned CritCapacity=32;
    mutable unsigned critCount{};
    // Entries below critCount are initialized on commit; untouched shots do
    // not clear a 256-byte buffer. Neither buffer enters save data or CRC.
    mutable int critAnimations[CritCapacity],critGroups[CritCapacity];
};
int Bearing(double dx,double dy);
struct DamageResult {
    int amount;
    int incoming{-1}, weapon{-1};
};
DamageResult Apply(const Shot*,TechnoClass&,const WarheadTypeClass*,int damage,int distance,bool forced);
// Each hand-off is consumed before dispatching re-entrant game code. A
// nested explosion or direct hit cannot inherit an outer projectile. The
// stack snapshots contain no retained DLL callbacks or ownership.
struct Explosion {
    inline static thread_local const Shot* pending{};
    const Shot* previous;
    explicit Explosion(const Shot& shot) : previous(pending) { pending=shot.incoming>=0 || shot.weapon || shot.intercepted || shot.firepower>=0. ? &shot : nullptr; }
    ~Explosion() { pending=previous; }
    static const Shot* Take() { auto* result=pending; pending=nullptr; return result; }
};
struct Hit {
    inline static thread_local const Hit* current{};
    const Hit* previous;
    const Shot* shot;
    const ObjectClass* target;
    const int* amount;
    Hit(const Shot* origin,const ObjectClass* victim,const int& value)
        : previous(current),shot(origin),target(victim),amount(&value) { current=this; }
    ~Hit() { current=previous; }
    static const Shot* Take(const ObjectClass* victim,const int& value)
    {
        if (!current || current->target!=victim || current->amount!=&value) return nullptr;
        const auto* result=current->shot;
        current=nullptr;
        return result;
    }
};
}
