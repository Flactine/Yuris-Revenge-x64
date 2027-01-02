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
// Separate from directional damage. A local cosmetic setting must never
// populate weapon/incoming for a rule that would have received no shot.
struct ImpactArt {
    int target{};
    float dx{},dy{};
    bool kinetic{};
};
struct Shot {
    const WeaponTypeClass* weapon{};
    int incoming{-1};
    bool reflected{};
    int attacker{}; // direct weapon owner at the synchronous impact boundary
    bool intercepted{};
    // The projectile hook runs before DamageArea, including NoCellSpread.
    // Nested explosions consume their own hand-off, never the outer pulse.
    enum class Effects : unsigned char { Pending, Native, Applied, Hit };
    Effects effects=Effects::Pending;
    double firepower=-1.; // shot-time multiplier; negative means no projectile snapshot
    // Synchronous deferred critical impact art. Native slots only, never a
    // provider pointer. This Shot is stack state, not saved object layout.
    static constexpr unsigned CritCapacity=32;
    mutable unsigned critCount{};
    // Entries below critCount are initialized on commit; untouched shots do
    // not clear a 256-byte buffer. Neither buffer enters save data or CRC.
    mutable int critAnimations[CritCapacity],critGroups[CritCapacity];
    ImpactArt art{};
};
int Bearing(double dx,double dy,bool inviso=false);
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
    inline static thread_local const ImpactArt* pendingArt{};
    inline static thread_local TechnoClass* areaTarget{};
    const Shot* previous;
    const ImpactArt* previousArt;
    TechnoClass* previousTarget;
    explicit Explosion(TechnoClass* target) : previous(pending),previousArt(pendingArt),previousTarget(areaTarget) {
        pending=nullptr;
        pendingArt=nullptr;
        areaTarget=target;
    }
    explicit Explosion(const Shot& shot) : Explosion(nullptr) {
        pending=shot.effects!=Shot::Effects::Pending || shot.incoming>=0 || shot.weapon || shot.intercepted || shot.firepower>=0. ? &shot : nullptr;
        pendingArt=&shot.art;
    }
    ~Explosion() { pending=previous; pendingArt=previousArt;areaTarget=previousTarget; }
    static const Shot* Take(const ImpactArt** art=nullptr,TechnoClass** target=nullptr) {
        auto* result=pending;
        if (art) *art=pendingArt;
        if (target) *target=areaTarget;
        pending=nullptr;
        pendingArt=nullptr;
        areaTarget=nullptr;
        return result;
    }
};
struct Hit {
    enum Kind { Direct, Shared };
    inline static thread_local const Hit* current{};
    const Hit* previous;
    const Shot* shot;
    const ObjectClass* target;
    const int* amount;
    const ImpactArt* art;
    Kind kind;
    Hit(const Shot* origin,const ObjectClass* victim,const int& value,const ImpactArt* effects=nullptr,Kind k=Direct)
        : previous(current),shot(origin),target(victim),amount(&value),
          art(effects ? effects : origin && k==Direct ? &origin->art : nullptr),kind(k) { current=this; }
    ~Hit() { current=previous; }
    static const Shot* Take(const ObjectClass* victim,const int& value,const ImpactArt** art=nullptr,const Shot** credit=nullptr)
    {
        if (credit) *credit=nullptr;
        if (!current || current->target!=victim || current->amount!=&value) return nullptr;
        if (art) *art=current->art;
        const auto* hit=current;
        current=nullptr;
        // A synchronous share carries kill credit and the incoming angle.
        // Only direct contacts can trigger reflection or weapon effects.
        if (credit) *credit=hit->shot;
        return hit->kind==Direct ? hit->shot : nullptr;
    }
};
}
