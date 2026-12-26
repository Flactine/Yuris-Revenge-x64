// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_combat.h"
#include "shields.h"
#include "bullettype.h"
#include "team_decisions_runtime.h"
#include "service_lookup.h"
#include "unit_hull.h"
#include "unittype.h"
#include "unit.h"
#include "ai_ini.h"
#include "aitrig.h"
#include "session.h"
#include "factory.h"
#include "weapon.h"
#include "warhead.h"
#include "team_combat_api.h"
#include "team_combat_orders.h"
#include "team_masks.h"
#include "yrpp_b_native.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_team.h"
#include <cmath>
#include "script_lists.h"
#include "service_lookup.h"
#include "globals.h"
#include "team.h"
#include "teamtype.h"
#include "foot.h"
#include "house.h"
#include "building.h"
#include "builtype.h"
#include "map.h"
#include "cell.h"
#include "_map.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "crc.h"
#include <vector>

namespace GameExtensions::TeamCombat {
namespace {
namespace Orders = TeamCombatOrders;
static_assert(sizeof(PhobosTeamCombatV1)==24 && sizeof(PH_CombatPlanV1)==32 && sizeof(PH_CombatTargetV1)==40);
const PhobosTeamCombatV1* Service()
{
    auto* api = Lookup<PhobosTeamCombatV1>(PH_TEAM_COMBAT_SERVICE,1);
    return api && api->semantics==1 && api->plan && api->score ? api : nullptr;
}

struct Search {
    const PH_CombatPlanV1& plan;
    FootClass& leader;
    HouseClass* enemy;
    int zone;
    YR_TargetPlanV1 target;

    static bool EnemyControl(const HouseClass& owner,const TechnoClass& t)
    {
        const TechnoClass* controller=t.MindControlledBy;
        return t.IsMindControlled() && !owner.Is_Ally(static_cast<const ObjectClass*>(controller));
    }

    // Mix builds a ticket per available object in scenario order. Only
    // the first member's diplomacy is used here, not the leader's zone.
    bool Ticket(TechnoClass& t,const HouseClass& owner) const
    {
        if (!t.IsActive || !t.IsDown || !t.House || t.Strength<=0 || t.IsInLimbo ||
            t.IsSinking || t.DestructionSettled || t.IsInTransport || t.Transporter || t.Absorbed)
            return false;
        const bool ally=owner.Is_Ally(t.House);
        if (plan.kind==PH_COMBAT_ATTACK ? ally && !EnemyControl(owner,t) : ally!=bool(plan.friendly))
            return false;
        return ScriptLists::TargetSlot(plan.value,t.Techno_Type_Class())>=0;
    }

    bool Accept(TechnoClass& t,bool listed=false) const
    {
        if (&t==&leader || !t.IsActive || !t.IsDown || !t.House || t.Strength<=0 || t.IsInLimbo ||
            t.IsSinking || t.DestructionSettled || t.IsInTransport || t.Transporter || t.Absorbed ||
            t.TemporalTargetingMe || t.IsBeingWarpedOut() || (enemy && t.House!=enemy)) return false;
        const bool ally=leader.House->Is_Ally(t.House);
        if (plan.kind==PH_COMBAT_ATTACK) {
            if (leader.House==t.House || (ally && !EnemyControl(*leader.House,t))) return false;
        } else if (bool(plan.friendly)!=ally) return false;
        const auto* type = t.Techno_Type_Class();
        if (!type || (t.Fetch_RTTI()==RTTI_BUILDING && static_cast<BuildingClass&>(t).Class->IsInvisibleInGame))
            return false;
        if (plan.list ? !listed && ScriptLists::TargetSlot(plan.value,type)<0 : !TeamMasks::Test(t,target,leader))
            return false;
        const auto* own = leader.Techno_Type_Class();
        if (type->Naval) {
            if (t.Cloak==CLOAKED && type->Underwater && (own->NavalTargeting==0 || own->NavalTargeting==6))
                return false;
            if (own->LandTargeting==1 && Map[t.Center_Coord()].Land_Type()!=LAND_WATER) return false;
        }
        if (t.Cloak==CLOAKED && !plan.friendly && !Map[t.Center_Coord()].Is_Sensed(leader.House->HeapID))
            return false;
        if (plan.kind==PH_COMBAT_MOVE) return Orders::CanMoveTo(leader,t);
        if (!type->IsLegalTarget || (own->VHPScan==2 && t.EstimatedHealth<=0) ||
            (t.CurrentMission!=MISSION_NONE && t.Current_Mission_Control().IsNoThreat)) return false;
        if (zone!=-1) {
            auto cell = t.Get_Cell();
            if (Map.Get_Cell_Zone(&cell,own->MZone,t.IsOnBridge)!=zone) return false;
        }
        return Orders::CanAttack(leader,t);
    }

    TechnoClass* Find(const PhobosTeamCombatV1& api,int sampling,FootClass* first,bool& noType) const
    {
        const bool drawType=plan.random && plan.list && sampling==YR_B2_SAMPLE_TYPE;
        noType=drawType;
        if (drawType && (!first || !first->House)) return nullptr;
        // Only on acquisition after loss or a retry. Global masks may match
        // any owner anywhere. A spatial query cannot preserve scenario order
        // or evaluate diplomacy, zone and current weapon eligibility by type.
        // Retain pointers only for one draw, never across a frame.
        std::vector<TechnoClass*> candidates;
        TechnoClass* best = nullptr;
        double highest = 0;
        auto rank = [&](TechnoClass& t) {
            PH_CombatTargetV1 data{};
            data.distance = leader.Distance(&t);
            if (plan.threat) {
                const auto* type = t.Techno_Type_Class();
                data.risk = type->Risk;
                data.health = t.Strength;
                data.maximum = type->MaxStrength;
                data.estimated = t.EstimatedHealth;
                data.vhp = leader.Techno_Type_Class()->VHPScan;
                if (type->SpecialThreatValue>0)
                    data.special = type->SpecialThreatValue*Rule->TargetSpecialThreatCoefficientDefault;
                if (t.House->Enemy==leader.House->HeapID) data.enemy_bonus = Rule->EnemyHouseThreatBonus;
            }
            const double value = api.score(&plan,&data);
            if (std::isfinite(value) && (!best || value>highest)) { best=&t; highest=value; }
        };
        for (int i=0; i<Technos.Count(); ++i) {
            auto* t = Technos[i];
            if (!t || !(drawType ? Ticket(*t,*first->House) : Accept(*t))) continue;
            if (sampling!=YR_B2_SCORE_ALL) candidates.push_back(t);
            else rank(*t);
        }
        if (!candidates.empty()) {
            noType=false;
            auto* chosen=candidates[Scen->RandomNumber(0,int(candidates.size())-1)];
            if (sampling==YR_B2_SAMPLE_OBJECT) return chosen;
            auto* type=chosen->Techno_Type_Class();
            // Reuse the one draw's candidates. Check reachability, weapon
            // and visibility only for the selected type, with no redraw.
            if (drawType && first->House!=leader.House) {
                // Different diplomatic filters: the first member's pool
                // need not contain the leader's match of this same type.
                for (int i=0;i<Technos.Count();++i) {
                    auto* t=Technos[i];
                    if (t && t->Techno_Type_Class()==type && Accept(*t,true)) rank(*t);
                }
            } else {
                for (auto* t : candidates)
                    if (t->Techno_Type_Class()==type && (!drawType || Accept(*t,true))) rank(*t);
            }
        }
        return best;
    }
};

void Release(TeamClass& team)
{
    auto* old = dynamic_cast<TechnoClass*>(team.MissionTarget);
    team.Target = nullptr;
    team.MissionTarget = nullptr;
    if (old) Orders::Stop(team,old);
}
bool Finish(TeamClass& team)
{
    Release(team);
    Reset(team.Combat);
    return true;
}
}

bool Available() { return Service()!=nullptr; }

bool Valid(const State& s)
{
    return s.retries>=-1 && s.distance>=0 && s.reward>=0 && s.mode<=2 && s.active<=2 &&
        s.waiting<=1 && s.killed<=1 && (!s.waiting ? !s.retryStart : s.active && s.retries && !s.killed) &&
        (!s.killed || s.active==1);
}

void Reset(State& s)
{
    if (s.active==2) { s.mode=0; s.distance=0; }
    s.retries=0;
    s.active=s.killed=s.waiting=0;
    s.retryStart=0;
}

void Killed(TechnoClass& killer,TechnoClass& victim)
{
    if (!killer.Is_Foot()) return;
    auto* team = static_cast<FootClass&>(killer).Team;
    if (!team || team->Combat.active!=1 || team->MissionTarget!=&victim || team->Combat.killed) return;
    team->Combat.killed=1;
    if (team->Combat.reward) {
        TeamFlow::Reward(*team,B2::Award(B2::Team(),team->Combat.reward));
    }
}

bool Step(TeamClass& team,int id,int argument)
{
    const auto* api = Service();
    PH_CombatPlanV1 p{};
    if (!api || !Scen || !Rule || api->plan(id,argument,&p)!=1) return false;
    auto& s = team.Combat;
    switch (p.kind) {
    case PH_COMBAT_WAIT: if (p.value>=-1) s.retries=p.value; return true;
    case PH_COMBAT_DISTANCE: s.distance=p.value>0 ? p.value : 0; return true;
    case PH_COMBAT_END_MODE: if (unsigned(p.value)<=2) s.mode=static_cast<unsigned char>(p.value); return true;
    case PH_COMBAT_REWARD: if (p.value>=0) s.reward=p.value; return true;
    case PH_COMBAT_ENEMY:
        if (team.House) team.House->ScriptEnemyOverride=B2::Enemy(B2::Team(),p.value,
            []{return Scen->RandomNumber(0,1);});
        return true;
    case PH_COMBAT_ATTACK: case PH_COMBAT_MOVE: break;
    default: return true;
    }
    const bool attack = p.kind==PH_COMBAT_ATTACK;
    s.active=attack ? 1 : 2;
    if (s.killed) {
        if (p.single) return Finish(team);
        s.killed=0;
        Release(team);
    }
    const auto* policy=B2::Team();
    if (s.waiting) {
        if (unsigned(Frame)-s.retryStart<B2::Retry(policy,id,s.retries)) return false;
        s.waiting=0;
        s.retryStart=0;
        if (s.retries>0) --s.retries;
    }
    const auto predicate=p.list ? YR_TargetPlanV1{} : B2::Target(policy,p.value);
    if (p.list ? !ScriptLists::TargetCount(p.value) :
        (predicate.predicate<YR_B2_ANY || predicate.predicate>YR_B2_LAND)) return Finish(team);
    auto* leader = Orders::Leader(team,attack);
    if (!leader || !leader->House || !team.House || !team.Class) return Finish(team);
    const int overrideMode = team.House->ScriptEnemyOverride;
    const bool restricted = overrideMode<0 ? team.Class->OnlyTargetHouseEnemy : overrideMode==1;
    auto* owner = leader->House;
    Search search{p,*leader,nullptr,-1,predicate};
    if (!p.friendly && restricted && unsigned(owner->Enemy)<unsigned(Houses.Count()))
        search.enemy=Houses[owner->Enemy];
    const auto zoneType = leader->Techno_Type_Class()->MZone;
    if (attack && leader->Fetch_RTTI()!=RTTI_AIRCRAFT && unsigned(zoneType)<MZONE_COUNT && Map.Zones[zoneType]) {
        auto cell = leader->Get_Cell();
        search.zone=Map.Get_Cell_Zone(&cell,zoneType,leader->IsOnBridge);
    }
    auto* focus = dynamic_cast<TechnoClass*>(team.MissionTarget);
    if (!focus || !search.Accept(*focus)) {
        if (team.MissionTarget) Release(team);
        bool noType=false;
        focus=search.Find(*api,B2::Sampling(policy,id,argument,p.random),team.Get_Member(),noType);
        if (!focus) {
            if (noType || !s.retries) return Finish(team);
            s.waiting=1;
            s.retryStart=unsigned(Frame);
            return false;
        }
        s.retries=0;
        team.MissionTarget=focus;
        team.Target=focus;
    }
    if (attack) return Orders::Attack(team,*focus) ? false : Finish(team);
    return Orders::Move(team,*leader,*focus,s.distance,s.mode) ? Finish(team) : false;
}

void Checksum(const TeamClass& team,CRCEngine& crc)
{
    const auto& s = team.Combat;
    if (!s.active && !s.mode && !s.distance && !s.retries && !s.reward) return;
    crc(s.retries); crc(s.distance); crc(s.reward); crc(int(s.retryStart));
    crc(int(s.mode | s.waiting<<8 | s.killed<<16 | s.active<<24));
    if (s.active && team.MissionTarget) crc(team.MissionTarget->Fetch_ID());
}
}

#include "ai_team_runtime.inc"

#include "ai_field_runtime.inc"
