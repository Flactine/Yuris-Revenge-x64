// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_combat.h"
#include "team_combat_api.h"
#include "team_combat_orders.h"
#include "team_masks.h"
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

    bool Accept(TechnoClass& t) const
    {
        if (&t==&leader || !t.IsActive || !t.IsDown || !t.House || t.Strength<=0 || t.IsInLimbo ||
            t.IsSinking || t.DestructionSettled || t.IsInTransport || t.Transporter || t.Absorbed ||
            t.TemporalTargetingMe || t.IsBeingWarpedOut() || (enemy && t.House!=enemy)) return false;
        if (bool(plan.friendly)!=(leader.House==t.House || leader.House->Is_Ally(t.House))) return false;
        const auto* type = t.Techno_Type_Class();
        if (!type || (t.Fetch_RTTI()==RTTI_BUILDING && static_cast<BuildingClass&>(t).Class->IsInvisibleInGame))
            return false;
        if (plan.list ? ScriptLists::TargetSlot(plan.value,type)<0 : !TeamMasks::Match(t,plan.value,leader))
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

    TechnoClass* Find(const PhobosTeamCombatV1& api) const
    {
        // Only random commands retain candidates. One scenario draw, weighted by
        // actual eligible objects, then rank only objects of the selected type.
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
            if (!best || value>highest) { best=&t; highest=value; }
        };
        for (int i=0; i<Technos.Count(); ++i) {
            auto* t = Technos[i];
            if (!t || !Accept(*t)) continue;
            if (plan.random) candidates.push_back(t);
            else rank(*t);
        }
        if (!candidates.empty()) {
            auto* type = candidates[Scen->RandomNumber(0,int(candidates.size())-1)]->Techno_Type_Class();
            for (auto* t : candidates) if (t->Techno_Type_Class()==type) rank(*t);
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
        TeamFlow::Reward(*team,team->Combat.reward);
        team->Combat.reward=0;
    }
}

bool Step(TeamClass& team,int id,int argument)
{
    const auto* api = Service();
    PH_CombatPlanV1 p{};
    if (!api || !Scen || !Rule || !api->plan(id,argument,&p)) return false;
    auto& s = team.Combat;
    switch (p.kind) {
    case PH_COMBAT_WAIT: s.retries=p.value; return true;
    case PH_COMBAT_DISTANCE: s.distance=p.value>0 ? p.value : 0; return true;
    case PH_COMBAT_END_MODE: s.mode=static_cast<unsigned char>(p.value); return true;
    case PH_COMBAT_REWARD: s.reward=p.value; return true;
    case PH_COMBAT_ENEMY:
        if (team.House) team.House->ScriptEnemyOverride=p.value==2 ? Scen->RandomNumber(0,1) : p.value;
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
    if (s.waiting) {
        if (unsigned(Frame)-s.retryStart<30u) return false;
        s.waiting=0;
        s.retryStart=0;
        if (s.retries>0) --s.retries;
    }
    if (p.list ? !ScriptLists::TargetCount(argument) : (argument<1 || argument>40)) return Finish(team);
    auto* leader = Orders::Leader(team,attack);
    if (!leader || !leader->House || !team.House || !team.Class) return Finish(team);
    const int overrideMode = team.House->ScriptEnemyOverride;
    const bool restricted = overrideMode<0 ? team.Class->OnlyTargetHouseEnemy : overrideMode==1;
    auto* owner = leader->House;
    Search search{p,*leader,nullptr,-1};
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
        focus=search.Find(*api);
        if (!focus) {
            if (!s.retries) return Finish(team);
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
