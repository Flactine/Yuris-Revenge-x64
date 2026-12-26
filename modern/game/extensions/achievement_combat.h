// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "control_session.h"
#include "techno.h"
#include "techtype.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "weapon.h"
#include "warhead.h"
#include "globals.h"
#include <cstdio>
namespace GameExtensions::AchievementCombat {
inline bool Local(const HouseClass* owner) {
    return owner && owner==PlayerPtr && Control::TrackingEvents();
}
inline bool Enemy(const HouseClass* local,const HouseClass* other) {
    return local && other && other->Class && !other->Class->IsMultiplayPassive &&
        local!=other && !local->Is_Ally(other);
}
// Snapshot before receive-hit callbacks. Completion never dereferences the
// attacker, whose last shot can destroy or transfer it during nested damage.
struct Damage {
    int id{};
    bool desolator{},overheat{},engineer{};
    Damage(const TechnoClass& victim,const WarheadTypeClass* wh,const TechnoClass* attacker) {
        if (!Control::TrackingEvents()) return;
        const auto* type=victim.Techno_Type_Class();
        if (!type) return;
        id=victim.Fetch_ID();
        overheat=Local(victim.House) && attacker==&victim && wh &&
            Control::EventTypeInGroup("OverheatTypes",type->Name()) &&
            Control::EventTypeInGroup("OverheatWarheads",wh->Name());
        if (!attacker || !Local(attacker->House)) return;
        const auto* source=attacker->Techno_Type_Class();
        const auto* primary=attacker->Get_Class_Weapon_Data(0);
        desolator=victim.Fetch_RTTI()==RTTI_INFANTRY && Enemy(PlayerPtr,victim.House) && source &&
            Control::EventTypeInGroup("DesolatorTypes",source->Name()) &&
            primary && primary->Weapon && primary->Weapon->WarheadPtr==wh;
        engineer=(victim.Fetch_RTTI()==RTTI_UNIT || victim.Fetch_RTTI()==RTTI_AIRCRAFT) &&
            attacker->Fetch_RTTI()==RTTI_INFANTRY &&
            static_cast<const InfantryClass*>(attacker)->Class &&
            static_cast<const InfantryClass*>(attacker)->Class->IsEngineer;
    }
    void Complete(ResultType result,int before,int after) const {
        if (engineer && after>before) Control::SetEventFlag("EngineerVehicleRepairs");
        if ((!desolator && !overheat) || result!=RESULT_DESTROYED || id<=0) return;
        char key[64]; sprintf_s(key,"Dmg.%d",id);
        if (Control::ReadEventFlag(key)) return;
        Control::SetEventFlag(key);
        if (desolator) Control::AddEventFlag("DesolatorKills");
        if (overheat) Control::SetEventFlag("OverheatDeath");
    }
};
struct Overload {
    inline static thread_local const Overload* current{};
    const Overload* previous=current;
    int id{-1};
    explicit Overload(const TechnoClass* unit) {
        if (unit && Local(unit->House) && unit->Techno_Type_Class() &&
            Control::EventTypeInGroup("OverloadTypes",unit->Techno_Type_Class()->Name())) id=unit->Fetch_ID();
        current=this;
    }
    ~Overload() { current=previous; }
};
inline void Died(const TechnoClass& unit) {
    if (Overload::current && Overload::current->id==unit.Fetch_ID() && Local(unit.House))
        Control::SetEventFlag("MindOverloadDeath");
}
struct Curtain {
    inline static thread_local Curtain* current{};
    Curtain* previous=current;
    bool observe{},hit{};
    explicit Curtain(bool accepted):observe(accepted && Control::TrackingEvents()) { current=this; }
    ~Curtain() {
        current=previous;
        if (observe && !hit) Control::SetEventFlag("EmptyIronCurtain");
    }
    static void Target(int duration,bool force) {
        if (current && current->observe && duration>0 && !force) current->hit=true;
    }
};
}
