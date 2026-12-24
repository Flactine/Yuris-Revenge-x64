// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"
#include "mission.hh"
class TechnoClass;
class ObjectClass;

namespace GameExtensions::Battle::SharedOrders {
constexpr int Marker=6;
constexpr bool SameOwner(int sent,int current) noexcept {
    return sent>0 && sent==current;
}
inline bool Grant(const HouseClass* owner,const AbstractClass* actor,int issuer) noexcept {
    if (issuer<0 || !Enabled(YR_B_ECONOMY)) return false;
    auto e=Native(YR_B_ECONOMY,0,owner,actor);
    e.kind=YR_B_ECON_SHARE;
    e.instance=issuer;
    return Reduce(e,0,1)==1;
}
template<class Wire>
bool Format(const Wire& m) noexcept {
    if (m.IsPlanningEvent!=Marker || m.Follow.RTTI!=RTTI_NONE || m.Follow.ID<=0) return false;
    const auto target=m.Target.RTTI, dest=m.Destination.RTTI;
    switch (m.Mission) {
        case MISSION_MOVE: return target==RTTI_NONE && dest==RTTI_CELL;
        case MISSION_GUARD: return target==RTTI_NONE && dest==RTTI_NONE;
        case MISSION_GUARD_AREA: return target==RTTI_CELL && dest==RTTI_NONE;
        case MISSION_ATTACK: return target==RTTI_ABSTRACT && dest==RTTI_NONE;
        default: return false;
    }
}
template<class Wire>
void Stamp(Wire& m,int owner) noexcept {
    m.IsPlanningEvent=Marker;
    m.Follow.RTTI=RTTI_NONE;
    m.Follow.ID=owner;
}
template<class Wire>
void ClearStamp(Wire& m) noexcept {
    m.Follow.ID=0;
    m.IsPlanningEvent=0;
}
bool Permitted(const TechnoClass&,const HouseClass*);
bool Local(const ObjectClass*);
bool CanMove(const TechnoClass&);
bool Allowed(const TechnoClass&,const HouseClass*,int mission,const AbstractClass* target,const AbstractClass* dest);
}
