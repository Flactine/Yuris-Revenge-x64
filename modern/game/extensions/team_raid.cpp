// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_raid.h"
#include "yrpp_timer.hpp"
#include "team_raid_api.h"
#include "yrpp_b2_access.h"
#include "team_raid_orders.h"
#include "map_rules.h"
#include "service_lookup.h"
#include "team.h"
#include "house.h"
#include "houstype.h"
#include "building.h"
#include "builtype.h"
#include "foot.h"
#include "globals.h"
#include "session.h"
#include "ccini.h"
#include "rules.h"
#include "_rules.h"
#include "crc.h"
#include <algorithm>
#include <cstdint>

namespace GameExtensions::TeamRaid {
namespace {
namespace Orders = TeamRaidOrders;
static_assert(sizeof(PhobosTeamRaidV1)==24 && sizeof(PH_RaidPlanV1)==12 && sizeof(State)==12);
uint32_t flags{};
constexpr uint32_t Assisted=1, CaptureRaids=2;
constexpr uint8_t Approach=1, Unload=2, Capture=3;

const PhobosTeamRaidV1* Service()
{
    const auto* api = Lookup<PhobosTeamRaidV1>(PH_TEAM_RAID_SERVICE,1);
    return api && api->semantics==1 && api->review && api->rank ? api : nullptr;
}

int DistanceSquared(Cell a,Cell b)
{
    const int64_t x=int(a.X)-b.X, y=int(a.Y)-b.Y;
    return int(std::min<int64_t>(INT_MAX,x*x+y*y));
}

bool Eligible(const BuildingClass& site,const HouseClass& owner,const HouseClass& enemy)
{
    const auto* house=site.House;
    const auto* type=site.Class;
    if (!house || !house->Class || !type || !site.IsActive || !site.IsDown || site.IsInLimbo ||
        site.DestructionSettled || site.Strength<=0 || site.MindControlledBy || site.IsSinking ||
        !site.IsDiscoveredByComputer || !type->IsCaptureable || site.IsBeingWarpedOut() ||
        site.CurrentMission==MISSION_DECONSTRUCTION || site.MissionQueue==MISSION_DECONSTRUCTION ||
        (house!=&enemy && !house->Class->IsMultiplayPassive) || owner.Is_Ally(house)) return false;
    return type->ToBuild!=RTTI_NONE || Rule->NeutralTechBuildings.Is_In_List(type);
}

BuildingClass* Find(TeamClass& team,FootClass& leader,const HouseClass& enemy,
    const PhobosTeamRaidV1& api,int budget)
{
    const int count=Buildings.Count();
    if (!count || budget<=0) return nullptr;
    auto& cursor=team.Raid.cursor;
    cursor%=uint32_t(count);
    auto* owner=team.House;
    const Cell base=enemy.Get_Base_Center(), from=leader.Get_Cell();
    if (base==CELL_NONE) return nullptr;
    int best=INT_MAX;
    BuildingClass* result=nullptr;
    // Consecutive windows avoid the blind spots of a fixed coprime stride.
    for (int n=std::min({budget,count,48}); n>0; --n) {
        auto* site=Buildings[cursor];
        if (++cursor==uint32_t(count)) cursor=0;
        if (!site || !Eligible(*site,*owner,enemy)) continue;
        const Cell cell=site->Get_Cell();
        const int score=api.rank(DistanceSquared(base,cell),DistanceSquared(from,cell));
        if (score>=0 && score<best && Orders::Reachable(leader,*site)) {
            best=score;
            result=site;
        }
    }
    return result;
}
}

bool Available() { return Service()!=nullptr; }
void Clear() { flags=0; }

uint32_t Configure(CCINIClass* map,bool restoring,uint32_t saved)
{
    if (restoring) return flags=saved;
    if (const auto* p=B2::Team(true); p && p->raid) {
        ConfigView view(map,nullptr);
        uint32_t selected=UINT32_MAX;
        if (p->raid(&view,&selected)==1 && !(selected & ~(Assisted|CaptureRaids))) return flags=selected;
    }
    auto source=[&](const char* key) {
        return map && map->Is_Present("AI",key) ? map : RuleINI;
    };
    char mode[32]{};
    const char* key="AI.System.Mode";
    if (auto* ini=source(key)) ini->Get_String("AI",key,"",mode,sizeof(mode));
    flags=!_stricmp(mode,"Assisted") ? Assisted : 0;
    key="AI.Strategy.CaptureRaids";
    if (auto* ini=source(key); ini && ini->Get_Bool("AI",key,false)) flags|=CaptureRaids;
    return flags;
}

bool Enabled(const HouseClass& house)
{
    return flags==(Assisted|CaptureRaids) && Session.Type!=GAME_NORMAL && !house.IsDefeated &&
        house.Class && !house.Class->IsMultiplayPassive && !house.Is_Human_Player() && MapRules::Active();
}

bool Valid(const State& state)
{
    if (!state.phase || state.phase==Unload)
        return !state.started && !state.cursor && !state.nextReview;
    return (state.phase==Approach || state.phase==Capture) && state.nextReview<=1219 &&
        (state.phase!=Capture || !state.cursor);
}

void Cancel(TeamClass& team)
{
    if (team.Raid.phase==Capture || team.Raid.phase==Approach)
        Orders::Stop(team,team.RaidObjective,team.Raid.phase==Capture);
    team.RaidObjective=nullptr;
    team.Raid={};
}

bool Step(TeamClass& team,bool capture)
{
    const auto* api=Service();
    auto& state=team.Raid;
    auto* owner=team.House;
    auto finish=[&]() { Cancel(team); return true; };
    if (!api || !owner || !Rule || !Enabled(*owner)) return finish();
    const auto phase=capture ? Capture : Approach;
    if (state.phase!=phase) {
        if (capture && (state.phase!=Unload || !team.RaidObjective)) return finish();
        if (!capture && state.phase) Cancel(team);
        state={unsigned(Frame),capture ? 0u : unsigned(team.CreationFrame)+unsigned(Frame)/20u*31u,0,phase};
    }
    PH_RaidPlanV1 plan{};
    switch (api->review(capture,YRpp::ElapsedFrames(unsigned(Frame),state.started),state.nextReview,&plan)) {
    case PH_RAID_SLEEP: return false;
    case PH_RAID_REVIEW: break;
    default: return finish();
    }
    if (plan.next_review>1219 || plan.radius<0) return finish();
    state.nextReview=uint16_t(plan.next_review);
    auto* enemy=unsigned(owner->Enemy)<unsigned(Houses.Count()) ? Houses[owner->Enemy] : nullptr;
    if (!enemy || enemy->IsDefeated || owner->Is_Ally(enemy)) return finish();
    auto* leader=Orders::Leader(team,capture);
    if (!leader) return finish();
    auto* site=team.RaidObjective;
    if (site && !Eligible(*site,*owner,*enemy)) {
        if (capture) return finish();
        Orders::Stop(team,site,false);
        team.RaidObjective=site=nullptr;
    }
    if (capture) {
        if (!site || Orders::Capture(team,*site,plan.radius)) return finish();
        return false;
    }
    if (!site) {
        site=Find(team,*leader,*enemy,*api,plan.budget);
        if (!site) return false;
        team.RaidObjective=site;
    }
    if (!Orders::Approach(team,*site,plan.radius)) return false;
    state={0,0,0,Unload};
    return true;
}

void Checksum(const TeamClass& team,CRCEngine& crc)
{
    const auto& s=team.Raid;
    if (!s.phase) return;
    crc(int(s.phase)); crc(int(s.started)); crc(int(s.cursor)); crc(int(s.nextReview));
    if (team.RaidObjective) crc(team.RaidObjective->Fetch_ID());
}
}
