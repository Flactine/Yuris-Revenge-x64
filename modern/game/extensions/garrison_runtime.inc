// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/garrison_runtime.h"
#include "game/extensions/transport_geometry.h"
#include "game/engine_combat.h"
#include "target.h"
#include "index.h"
#include <set>
namespace GameExtensions::Garrison {
// Explicit orders bypass this filter. Risk includes occupants and bunker weapons.
bool AutomaticTarget(const TechnoClass& target)
{
    return target.Fetch_RTTI()!=RTTI_BUILDING || target.Risk()!=0;
}

// Match GarrisonModel::RosterRelationship. The building owner suffices
// for an empty site. A mixed roster has no single representative owner.
// Only configured occupied sites need the seat check during hover/arrival.
// There is no per-site alliance index and alliances can change in place.
static bool AllowsOccupier(const BuildingClass& site,HouseClass* house)
{
    if (!site.House || !house || !site.House->Class) return false;
    const bool campaign=Session.Type==GAME_NORMAL && house->Is_Player_Control() &&
        site.House->Is_Player_Control();
    const bool native=site.House==house || site.House->Class->IsMultiplayPassive || campaign;
    if (native && !site.Occupants.Count()) return true;
    const auto* rules=Units::Roster();
    if (!rules) return native;
    const auto allied=[&](HouseClass* other) { return other->Is_Ally(house) && house->Is_Ally(other); };
    const auto* name=site.Class->Name();
    const int count=site.Occupants.Count();
    if (!count) return native || rules->admit(name,allied(site.House),0);
    const bool allies=rules->admit(name,1,0)!=0;
    const bool contest=rules->admit(name,0,0)!=0;
    if (!allies && !contest) return native;
    if (allies && contest) return true;
    for (int i=0;i<count;++i) {
        const auto* member=site.Occupants[i];
        if (!member || !member->IsActive || member->Strength<=0 || !member->House ||
            member->House==house || (campaign && member->House->Is_Player_Control())) continue;
        if (!(allied(member->House) ? allies : contest)) return false;
    }
    return true;
}
bool Independent(const BuildingClass& site)
{
    if (firing==&site) return true;
    if (!RulesActive() || !site.CanOccupyFire() || !site.Class) return false;
    const auto* policy=Units::Roster();
    if (!policy) return false;
    if (policy->independent(site.Class->Name(),nullptr,0)) return true;
    // A mixed roster is itself a trigger. Only this occupied building's
    // seated members are relevant, including per-member opt-ins.
    const HouseClass* first=nullptr;
    for (int i=0;i<site.Occupants.Count();++i) {
        auto* p=site.Occupants[i];
        if (!p || !p->Class || !p->House) continue;
        if (policy->independent(site.Class->Name(),p->Class->Name(),first && p->House!=first)) return true;
        first=p->House;
    }
    return false;
}
// Garrison::CanCommand was membership-only: an issuer with its own occupant
// could command regardless of the site owner, and independent fire was a
// separate firing mode rather than a command gate. Campaign play can hand the
// local player several houses at once, and the old withdrawal scope covered
// every house under current-player control.
bool Controls(const BuildingClass& site,const HouseClass* issuer)
{
    if (!issuer || !site.House || !site.Occupants.Count() || !RulesActive()) return false;
    const bool allied=site.House==issuer || site.House->Is_Ally(issuer);
    const auto* policy=Units::Roster();
    if (!policy) return false;
    const bool campaign=Session.Type==GAME_NORMAL && issuer->Is_Player_Control();
    for (int i=0;i<site.Occupants.Count();++i) {
        const auto* member=site.Occupants[i];
        if (!member || !member->House) continue;
        if (policy->command(site.House->HeapID,issuer->HeapID,
                allied,member->House->HeapID)) return true;
        if (campaign && member->House->Is_Player_Control()) return true;
    }
    return false;
}
// Explicit orders have no scan deadline. Object IDs are positive and
// ground cells negative, so zero with this deadline means hold fire.
static bool Held(const YR_CounterValueV1& state)
{
    return state.frame==UINT32_MAX && state.value==0;
}
void Joined(BuildingClass& site,TechnoClass& incoming)
{
    if (!RulesActive() || !incoming.House) return;
    // Only on entry, consult this site's seats for the issuing house's
    // existing hold. Never inherit a stale order from an earlier visit.
    for (int i=0;i<site.Occupants.Count();++i) {
        auto* other=site.Occupants[i];
        if (!other || other==&incoming || other->House!=incoming.House) continue;
        YR_CounterValueV1 state{};
        if (Counters::Inspect(*other,"$Garrison",state) && state.extra==site.Fetch_ID() && Held(state)) {
            Mark(incoming,0,UINT32_MAX,site.Fetch_ID());
            return;
        }
    }
    if (incoming.CounterData) Mark(incoming,0,0,0);
}
bool Order(BuildingClass& site,HouseClass* issuer,int mission,AbstractClass* target)
{
    if (!site.IsActive || site.IsInLimbo || site.Strength<=0 || site.EMPLockRemaining ||
        (mission!=MISSION_STOP && mission!=MISSION_UNLOAD && mission!=MISSION_ATTACK && mission!=MISSION_GUARD) ||
        !Controls(site,issuer)) return false;
    if (mission==MISSION_UNLOAD) {
        site.Evacuate_Garrison(issuer);
        return true;
    }
    if (mission==MISSION_ATTACK && (!target || target==&site ||
        (target->Fetch_RTTI()!=RTTI_CELL && !target->Is_Techno()))) return true;
    // A ground order names a map cell, not a tracked object ID.
    int key=0;
    if (mission==MISSION_ATTACK) {
        if (target->Fetch_RTTI()==RTTI_CELL) {
            const auto c=static_cast<CellClass*>(target)->CellID;
            if (!Map.In_Radar(c)) return true;
            key=Transport::CellTarget(c.X,c.Y,MAP_CELL_W);
        } else key=target->Fetch_ID();
    }
    if (!Independent(site)) {
        // Independent fire off implies a single-owner roster, and the old code
        // issued one building-level order when the issuer had own members.
        // Returning false lets the event continue into the native dispatch,
        // which replays identically on every client; per-member marks would
        // never be consumed because Fire() only runs under Independent.
        // Without own members the old command gate swallowed the order.
        for (int i=0;i<site.Occupants.Count();++i) {
            auto* member=site.Occupants[i];
            if (member && member->House==issuer) return false;
        }
        return true;
    }
    for (int i=0;i<site.Occupants.Count();++i) {
        auto* member=site.Occupants[i];
        if (member && member->House==issuer)
            Mark(*member,key,
                mission==MISSION_GUARD ? 0u : UINT32_MAX,site.Fetch_ID());
    }
    return true;
}
static bool Fire(BuildingClass& site)
{
    if (firing || site.Contested || !Independent(site)) return true;
    const auto* policy=Units::Roster();
    if (!policy) return true;
    const int interval=policy->scan(site.Class->Name());
    const YR::Common::Combat::Engine::Identity identity(&site);
    std::set<int> claimed;
    const int count=site.Occupants.Count();
    const auto arm=site.Arm;
    const bool cloakDuringRearm=site.CanCloakDuringRearm;
    const int seat=site.FiringOccupantIndex,burst=site.BurstIndex,charge=site.ChargeTurretDelay;
    struct Scope { ~Scope() { firing=nullptr; } } scope;
    firing=&site;
    // Per-member reload and scan times survive saves in the native Arm and
    // local ledger. Native firing rotates the cursor, so select it explicitly.
    for (int i=0;i<count;++i) {
        auto* member=site.Occupants[i];
        if (!member || !member->Class || !member->House || !member->IsActive || member->Strength<=0) continue;
        YR_CounterValueV1 state{};
        if (!Counters::Inspect(*member,"$Garrison",state) || state.extra!=site.Fetch_ID()) state={};
        if (Held(state)) continue;
        if (int(member->Arm)>0) {
            if (state.value>0 && state.value<=INT_MAX) claimed.insert(int(state.value));
            continue;
        }
        site.FiringOccupantIndex=i;
        site.Arm=0;
        site.CanCloakDuringRearm=member->CanCloakDuringRearm;
        site.BurstIndex=member->BurstIndex;
        auto* data=site.Get_Class_Weapon_Data(0);
        auto* gun=data ? data->Weapon : nullptr;
        if (!gun || !gun->Bullet || !gun->WarheadPtr || gun->Suicide || gun->Spawner || gun->LimboLaunch) continue;
        const auto valid=[&](TechnoClass& t) {
            return t.IsActive && !t.IsInLimbo && t.Strength>0 && t.House && t.TClass && t.TClass->IsLegalTarget &&
                // Automatic scans and cached targets only. Explicit attacks below
                // keep their own legality check. Armed garrisons can add risk.
                AutomaticTarget(t) &&
                !member->House->Is_Ally(t.House) && t.IsClearlyVisibleTo(member->House) &&
                site.Can_Fire(&t,0,true)==FIRE_OK;
        };
        AbstractClass* dest=nullptr;
        if (state.frame==UINT32_MAX && state.value<=-1 && state.value>=-int(MAP_CELL_TOTAL)) {
            auto* cell=Map.Array[-1-int(state.value)];
            if (!cell || !Map.In_Radar(cell->CellID)) Mark(*member,0,0,site.Fetch_ID());
            else if (site.Can_Fire(cell,0,true)==FIRE_OK) dest=cell;
        } else if (state.frame==UINT32_MAX && state.value>0 && state.value<=INT_MAX) {
            auto* node=TargetTracker.Find_Index(int(state.value));
            auto* goal=node ? node->Data : nullptr;
            if (goal && goal->Fetch_ID()==int(state.value) && (goal->Fetch_RTTI()==RTTI_CELL ||
                (goal->Is_Techno() && static_cast<TechnoClass*>(goal)->IsActive &&
                 !static_cast<TechnoClass*>(goal)->IsInLimbo && static_cast<TechnoClass*>(goal)->Strength>0))) {
                if (site.Can_Fire(goal,0,true)==FIRE_OK) dest=goal;
            } else Mark(*member,0,0,site.Fetch_ID());
        } else if (state.frame>uint32_t(Frame)) {
            if (state.value>0 && state.value<=INT_MAX) {
                auto* node=TargetTracker.Find_Index(int(state.value));
                if (node && node->Data && node->Data->Is_Techno() && valid(*static_cast<TechnoClass*>(node->Data))) dest=node->Data;
            }
        } else {
            int distance=INT_MAX;
            bool shared=true;
            const int radius=(std::min)(int(MAP_CELL_W),(std::max)(0,gun->Range)/CELL_LEPTON_W+site.GetOccupyRangeBonus()+2);
            Units::Nearby(site,site.Center_Coord().As_Cell(),radius,[&](TechnoClass& t) {
                if (!valid(t)) return false;
                const bool taken=claimed.contains(t.Fetch_ID());
                const int d=site.Planar_Distance(&t);
                if (policy->prefer(t.House->Class && t.House->Class->IsMultiplayPassive && !t.TClass->CivilianEnemy,
                    taken,d,t.Fetch_ID(),shared,distance,dest ? int(dest->Fetch_ID()) : -1)) {
                    dest=&t; shared=taken; distance=d;
                }
                return false;
            });
            Mark(*member,dest?dest->Fetch_ID():0,unsigned(Frame)+unsigned(interval),site.Fetch_ID());
        }
        if (!dest) continue;
        claimed.insert(dest->Fetch_ID());
        // Like Garrison::FireScope, bind this seat's aim only during the
        // shot. Fire_At passes dest to the bullet but Predict_Target_Coord,
        // Fire_Direction and the damage estimate read the shooter's TarCom.
        auto* prior=site.TarCom;
        auto* oldObject=As_Object(prior);
        const YR::Common::Combat::Engine::Identity saved(oldObject);
        site.TarCom=dest;
        site.Fire_At(dest,0);
        if (!identity.Matches(&site)) return false;
        // A synchronous impact may remove either target or issue a new
        // command. Never restore a freed/reused object or overwrite a redirect.
        if (prior!=dest && (site.TarCom==dest || !site.TarCom)) {
            if (oldObject && (!saved.registration || !saved.Matches(oldObject) ||
                !oldObject->IsActive || oldObject->IsInLimbo)) prior=nullptr;
            site.TarCom=prior;
        }
        if (!site.IsActive || site.Strength<=0 || site.IsInLimbo) return false;
        if (site.Occupants.Count()!=count || site.Occupants[i]!=member) break;
        member->Arm=site.Arm;
        member->CanCloakDuringRearm=site.CanCloakDuringRearm;
        member->BurstIndex=site.BurstIndex;
    }
    site.FiringOccupantIndex=seat<site.Occupants.Count()?seat:0;
    site.BurstIndex=burst;
    site.ChargeTurretDelay=charge;
    site.Arm=arm;
    site.CanCloakDuringRearm=cloakDuringRearm;
    return true;
}
}
