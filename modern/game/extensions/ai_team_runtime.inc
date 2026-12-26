// SPDX-License-Identifier: GPL-3.0-or-later
// Included by team_combat.cpp: host-owned identities, references and orders.
#include "team_decisions_runtime.h"
#include "phase3_rules.h"
#include "ai_field_runtime.h"
#include "teamtype.h"
#include <unordered_set>
#include "game/cell_spread.h"
#include "builtype.h"
#include "script.h"
#include "taskforc.h"
#include <map>
#include <bit>
#include <tuple>
namespace GameExtensions::TeamDecisions {
namespace {
PH_TeamSettingsV1 settings{};
struct Pending {int origin=-1,frame=-1,first=-1,second=-1;};
Pending pending[32]{};
int releaseFrame=-1,released{};
struct Counted {int owner,type;int64_t group;};
std::map<std::pair<int,int64_t>,int> groups;
std::map<std::pair<int,int>,int> busy;
std::map<const TeamClass*,Counted> active;
bool indexed{};
int TriggerIndex(const AITriggerTypeClass* t) {
    return t ? AITriggerTypes.ID(const_cast<AITriggerTypeClass*>(t)):-1;
}
AITriggerTypeClass* Origin(const TeamClass& t) {
    return unsigned(t.ScheduleOrigin)<unsigned(AITriggerTypes.Count()) ? AITriggerTypes[t.ScheduleOrigin]:nullptr;
}
bool Preparing(const TeamClass& t) {
    return t.House && t.Class && !t.House->IsDefeated && !t.IsHasBeen && !t.IsMoving &&
        !t.IsFullStrength && !t.IsForcedActive && !t.IsLeaveMap;
}
int64_t Group(const AITriggerTypeClass& trigger) {
    return trigger.ScheduleRules.group>=0 ? int64_t(trigger.ScheduleRules.group)*2 : int64_t(TriggerIndex(&trigger))*2+1;
}
void Uncount(const TeamClass& t) {
    const auto it=active.find(&t);if (it==active.end()) return;
    const auto row=it->second;
    const auto g=groups.find({row.owner,row.group});if (g!=groups.end() && !--g->second) groups.erase(g);
    const auto b=busy.find({row.owner,row.type});if (b!=busy.end() && !--b->second) busy.erase(b);
    active.erase(it);
}
void Count(const TeamClass& t) {
    const auto* origin=Origin(t);
    if (!Preparing(t) || !origin) {Uncount(t);return;}
    const Counted row{t.House->Fetch_ID(),t.Class->Fetch_Heap_ID(),Group(*origin)};
    const auto it=active.find(&t);
    if (it!=active.end() && it->second.owner==row.owner && it->second.type==row.type && it->second.group==row.group) return;
    Uncount(t);active.emplace(&t,row);++groups[{row.owner,row.group}];++busy[{row.owner,row.type}];
}
void Index() {
    if (indexed) return;
    indexed=true;
    // Derived counters are absent from saves. Rebuild once, after the
    // reference barrier, and maintain only creation/transition/retirement.
    for (int i=0;i<Teams.Count();++i) if (Teams[i]) Count(*Teams[i]);
}
int CountGroup(const HouseClass& h,const AITriggerTypeClass& t) {
    const auto it=groups.find({h.Fetch_ID(),Group(t)});return it==groups.end() ? 0:it->second;
}
bool Busy(const HouseClass& h,const TeamTypeClass* t) {
    return t && busy.contains({h.Fetch_ID(),t->Fetch_Heap_ID()});
}
}
const PhobosTeamDecisionsV1* Service() {
    const auto* s=Lookup<PhobosTeamDecisionsV1>(PH_TEAM_DECISIONS_SERVICE,2);
    return s && s->semantics==1 && s->settings && s->trigger && s->patrol && s->close &&
        s->timeout && s->review ? s:nullptr;
}
const PH_TeamSettingsV1& Settings() {return settings;}
uint64_t Digest() {
    uint64_t hash=14695981039346656037ull;
    const auto word=[&](uint64_t v){hash=(hash^v)*1099511628211ull;};
    word(settings.extended_stray);word(settings.scheduler);word(settings.retarget);word(settings.review_interval);
    word(settings.hold);word(settings.assault_period);word(settings.assault_budget);
    word(std::bit_cast<uint64_t>(settings.risk));word(std::bit_cast<uint64_t>(settings.improvement));
    word(settings.search_radius);word(settings.scan_budget);word(settings.pair_budget);word(settings.order_budget);word(settings.horizon);word(settings.threat_radius);
    word(AIField::Digest());
    for (int i=0;i<AITriggerTypes.Count();++i) if (const auto* t=AITriggerTypes[i]) {
        const auto& r=t->ScheduleRules;word(i);word(r.group);word(r.priority);word(r.maximum);word(r.timeout);word(r.map_roles);
    }
    return hash;
}
void Clear() {
    AIField::Clear();
    settings={};for (auto& value:pending) value={};
    groups.clear();busy.clear();active.clear();indexed=false;releaseFrame=-1;released=0;
}
void Configure(CCINIClass* map,bool restoring) {
    Clear();AIField::Configure(map,restoring);
    const auto* api=Service();if (!api) return;
    ConfigView view(map,nullptr);
    if (api->settings(&view,&settings)!=1) {settings={};return;}
    // One configuration pass; never read INI sections in candidate updates.
    for (int i=0;i<AITriggerTypes.Count();++i) if (auto* trigger=AITriggerTypes[i]) {
        if (!restoring) {
            trigger->ScheduleRules={-1,0,-1,0};
            api->trigger(&view,trigger->Name(),&trigger->ScheduleRules);
            for (auto& cooldown:trigger->ScheduleCooldown) cooldown=0;
        }
    }
}
static int32_t __cdecl Occupied(void* context,int32_t radius) {
    if (!context || radius<=0 || radius>12*CELL_LEPTON_W) return -1;
    const auto& area=*static_cast<const Area*>(context);
    const auto limit=int64_t(radius)*radius;
    const auto it=std::upper_bound(area.samples.begin(),area.samples.end(),limit,
        [](int64_t d,const Area::Sample& sample){return d<sample.distance;});
    return it==area.samples.begin() ? 0:std::prev(it)->slots;
}
bool Close(FootClass& member,CellClass* center,int stray,bool moving,Area& area) {
    const auto* api=Service();
    if (!api || !settings.extended_stray || !center || stray<=0 || stray>12*CELL_LEPTON_W) return false;
    const int distance=member.Distance(center);
    if (distance<=stray) return true;
    if (distance>12*CELL_LEPTON_W) return false;
    const Coord origin=center->Center_Coord();
    if (area.x!=origin.X || area.y!=origin.Y) {
        area.x=origin.X;area.y=origin.Y;area.samples.clear();
        // One bounded spatial collection for this synchronous team pass,
        // shared by every member. It expires before any simulation update.
        AreaDamage::Cells cells(center->CellID,12);Cell at;
        const auto add=[&](Coord pos,int slots) {
            const int64_t dx=int64_t(pos.X)-origin.X,dy=int64_t(pos.Y)-origin.Y,d=dx*dx+dy*dy;
            if (d<=int64_t(12*CELL_LEPTON_W)*(12*CELL_LEPTON_W)) area.samples.push_back({int(d),slots});
        };
        while (cells.Next(at)) {
            if (!Map.Is_Valid(at)) continue;
            const auto& tile=Map[at];const bool deck=tile.IsUnderBridge;
            if (Hull::At(at,deck,true)) {add(tile.Center_Coord(),3);continue;}
            const auto start=area.samples.size();int infantry=0;
            for (auto* object=tile.Cell_Occupier(deck);object;object=object->Next) {
                if (!object->Is_Techno()) continue;
                auto* techno=static_cast<TechnoClass*>(object);
                if (!techno->IsActive || techno->IsInLimbo || techno->Strength<=0) continue;
                if (techno->Fetch_RTTI()==RTTI_BUILDING) {
                    const auto* type=static_cast<BuildingClass*>(techno)->Class;
                    if (type && !type->IsInvisibleInGame && !type->Fort.Passable) {
                        area.samples.resize(start);add(tile.Center_Coord(),3);break;
                    }
                } else if (techno->Fetch_RTTI()==RTTI_INFANTRY) {
                    if (infantry<3) {add(techno->Get_Coord(),1);++infantry;}
                } else {area.samples.resize(start);add(techno->Get_Coord(),3);break;}
            }
        }
        std::sort(area.samples.begin(),area.samples.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
        int slots=0;for (auto& sample:area.samples) {slots+=sample.slots;sample.slots=slots;}
    }
    return api->close(moving,1,stray,distance,&area,Occupied)==1;
}
bool ScheduleActive() {return settings.scheduler && Service();}
bool Admit(AITriggerTypeClass& trigger,HouseClass& house) {
    if (!ScheduleActive()) return true;
    Index();const auto& p=trigger.ScheduleRules;
    if (unsigned(house.HeapID)>=32 || trigger.ScheduleCooldown[house.HeapID]>Frame) return false;
    auto* first=trigger.Get_First_TeamType();auto* second=trigger.Get_Second_TeamType();
    const int needed=int(first!=nullptr)+int(second!=nullptr);
    if (!needed || Busy(house,first) || Busy(house,second)) return false;
    const int limit=p.maximum<0 ? needed:p.maximum;
    return limit>=needed && CountGroup(house,trigger)<=limit-needed;
}
int Priority(const AITriggerTypeClass& trigger) {return trigger.ScheduleRules.priority;}
void Picked(AITriggerTypeClass& trigger,HouseClass& house) {
    if (unsigned(house.HeapID)<32) {
        auto* first=trigger.Get_First_TeamType();auto* second=trigger.Get_Second_TeamType();
        pending[house.HeapID]={TriggerIndex(&trigger),Frame,first ? first->Fetch_Heap_ID():-1,second ? second->Fetch_Heap_ID():-1};
    }
}
void Created(TeamClass& team) {
    if (!ScheduleActive() || !team.House || unsigned(team.House->HeapID)>=32 || !team.Class) return;
    auto& choice=pending[team.House->HeapID];const int type=team.Class->Fetch_Heap_ID();
    if (choice.frame==Frame && (choice.first==type || choice.second==type)) {
        team.ScheduleOrigin=choice.origin;
        if (choice.first==type) choice.first=-1;else choice.second=-1;
    }
    if (indexed) Count(team);
}
void Ended(TeamClass& team) {if (indexed) Uncount(team);}
int Update(TeamClass& team) {
    if (!ScheduleActive() || !team.House || !team.Class || !team.Class->TaskForce) return 0;
    Index();Count(team);auto* origin=Origin(team);if (!origin || !Preparing(team)) return 0;
    if (releaseFrame!=Frame) {releaseFrame=Frame;released=0;}
    const PH_PreparationV1 p{team.ScheduleOrigin,team.CreationFrame,Frame,origin->ScheduleRules.timeout,
        team.Total,team.Class->TaskForce->Required_Object_Count(),int(team.IsMoving),int(team.IsFullStrength),
        int(team.IsForcedActive),int(team.IsReforming),team.ScheduleCancelling,released};
    const int result=Service()->timeout(&p);
    if (result!=2) return result==1;
    team.ScheduleCancelling=1;
    if (unsigned(team.House->HeapID)<32)
        origin->ScheduleCooldown[team.House->HeapID]=Frame>INT_MAX-300 ? INT_MAX:Frame+300;
    if (auto* first=team.Get_Member()) {
        first->IsAutocreateRecruitable=true;team.Remove(first);++released;
    }
    if (!team.Get_Member() && !team.Total && Preparing(team)) {
        team.IsHasBeen=true;team.IsAltered=true;Uncount(team);
    }
    return 1;
}
// Implemented below against the existing native target candidate pass.
#include "ai_team_exchange.inc"

bool Review(TeamClass& team) {
    const auto* api=Service();
    if (!api || !team.Class || !team.House || !team.Script || team.House->Is_Human_Player() ||
        team.House->IsDefeated || team.Suspended || team.IsReforming || team.IsRegrouping ||
        team.IsLeaveMap || (team.Class->Retarget<0 ? !settings.retarget:!team.Class->Retarget) ||
        (team.Class->IsSuicide && team.Class->Retarget!=1)) {team.ReviewHold=0;return false;}
    const auto mission=team.Script->Get_Current_Mission();const int action=int(mission.Mission);
    if (!((action==0 && mission.Data.Value>=1 && mission.Data.Value<=11 && mission.Data.Value!=8) ||
        (action>=10000 && action<=10017))) {team.ReviewHold=0;return false;}
    if (Frame<team.ReviewFrame || Frame-team.ReviewFrame<settings.review_interval) return team.ReviewHold!=0;
    team.ReviewFrame=Frame;
    auto* leader=TeamCombatOrders::Leader(team,true);
    auto* focus=dynamic_cast<TechnoClass*>(team.MissionTarget);
    if (!leader || !focus || !focus->IsActive || focus->IsInLimbo || focus->Strength<=0) {team.ReviewHold=0;return false;}
    static int budgetFrame=-1,scans=0,pairs=0,orders=0;
    if (budgetFrame!=Frame) {budgetFrame=Frame;scans=settings.scan_budget;pairs=settings.pair_budget;orders=settings.order_budget;}
    if (!pairs || !orders || !scans) return team.ReviewHold!=0;
    const auto* combat=TeamCombat::Service();if (!combat) return false;
    PH_CombatPlanV1 plan{};
    if (action==0) {plan.kind=PH_COMBAT_ATTACK;plan.value=mission.Data.Value;}
    else if (combat->plan(action,mission.Data.Value,&plan)!=1 || plan.kind!=PH_COMBAT_ATTACK) return false;
    const auto predicate=plan.list ? YR_TargetPlanV1{}:B2::Target(B2::Team(),plan.value);
    TeamCombat::Search search{plan,*leader,nullptr,-1,predicate};
    const Coord sampledLeader=leader->Center_Coord(),sampledFocus=focus->Center_Coord();
    const int sampledLine=team.Script->Current_Line();const auto* sampledScript=team.Script;
    auto current=Exchange(team,*leader,*focus,scans);--pairs;
    if (!current.known) {team.ReviewHold=0;return false;}
    TechnoClass* best=nullptr;PH_ExchangeV1 bestExchange{};
    double score=-1.e308;const int radius=settings.search_radius,width=2*radius+1,total=width*width;
    const Cell center=leader->Get_Cell();
    std::unordered_set<TechnoClass*> seen;
    for (int n=0;n<(std::min)(total,16) && scans>0 && pairs>0;++n) {
        const int ordinal=team.ReviewCursor++%total;--scans;
        const Cell at=center+Cell(ordinal%width-radius,ordinal/width-radius);
        if (!Map.Is_Valid(at)) continue;
        const auto& tile=Map[at];
        for (auto* object=tile.Cell_Occupier(tile.IsUnderBridge);object && pairs>0;object=object->Next) {
            if (!object->Is_Techno()) continue;
            auto* t=static_cast<TechnoClass*>(object);
            if (t==focus || !seen.insert(t).second || !search.Accept(*t)) continue;
            const auto value=Exchange(team,*leader,*t,scans);--pairs;
            if (!value.known) continue;
            const double rank=value.reward-settings.risk*value.loss-value.travel;
            if (value.eligible && value.dps>0 && (!best || rank>score)) {best=t;bestExchange=value;score=rank;}
        }
    }
    if (team.ReviewCursor>=total) team.ReviewCursor%=total;
    double cost=0;for (auto* member=team.Get_Member();member;member=member->Member)
        if (member->Techno_Type_Class()) cost+=(std::max)(0,member->Techno_Type_Class()->Cost_Of(member->House));
    if (team.Script!=sampledScript || team.Script->Current_Line()!=sampledLine || team.MissionTarget!=focus) return false;
    const auto leaderMoved=ExchangeForecast::Distance(sampledLeader,leader->Center_Coord());
    const auto focusMoved=ExchangeForecast::Distance(sampledFocus,focus->Center_Coord());
    const int choice=api->review(&current,best ? &bestExchange:nullptr,cost,settings.risk,settings.improvement,
        (std::max)(0,Frame-team.ReviewChanged),settings.hold,focusMoved,leaderMoved);
    if (choice==1 && best && search.Accept(*best)) {
        --orders;TeamCombatOrders::Stop(team,focus);team.Assign_Mission_Target(best);
        team.ReviewChanged=Frame;team.ReviewHold=0;
    } else if (choice==2) {
        if (!team.ReviewHold) {--orders;TeamCombatOrders::Stop(team,focus);}
        team.ReviewHold=1;
    } else team.ReviewHold=0;
    return team.ReviewHold!=0;
}
int Patrol(TeamClass& team,int argument,CellClass*& out) {
    const auto* api=Service();PH_PatrolV1 p{};
    const auto* combat=TeamCombat::Service();
    if (!api || !combat || api->patrol(argument,&p)!=1) return 0;
    const double ticks=Rule->PatrolTime*TICKS_PER_MINUTE;
    const int period=!(ticks>=1.) ? 1:ticks>=INT_MAX ? INT_MAX:int(ticks);
    if (team.PatrolArgument==argument && team.PatrolCell>0 && Frame>=team.PatrolReview && Frame-team.PatrolReview<period) {
        const int cell=team.PatrolCell-1;out=&Map[Cell(cell%MAP_CELL_W,cell/MAP_CELL_W)];return 1;
    }
    team.PatrolReview=Frame;team.PatrolArgument=argument;team.PatrolCell=0;
    auto* leader=TeamCombatOrders::Leader(team,p.attackable!=0);
    if (!leader || !leader->House) return 0;
    PH_CombatPlanV1 plan{};plan.kind=PH_COMBAT_MOVE;plan.list=p.list>=0;
    plan.value=plan.list ? p.list:p.mask;plan.friendly=p.allies;
    plan.threat=p.mode<=1;plan.farther=p.mode==1 || p.mode==3;
    const auto predicate=plan.list ? YR_TargetPlanV1{}:B2::Target(B2::Team(),p.mask);
    if (plan.list ? !ScriptLists::TargetCount(p.list):predicate.predicate<YR_B2_ANY) return 0;
    TeamCombat::Search search{plan,*leader,nullptr,-1,predicate};
    bool ignored=false;TechnoClass* target=nullptr;
    if (p.mode!=4 && !p.attackable) target=search.Find(*combat,YR_B2_SCORE_ALL,team.Get_Member(),ignored);
    else {
        double best=-1.e308;
        // Acquisition only: global target masks must preserve scenario-order
        // ties. No world pass while maintaining an existing combat target.
        for (int i=0;i<Technos.Count();++i) {
            auto* t=Technos[i];if (!t || !search.Accept(*t) || (p.attackable && !TeamCombatOrders::CanAttack(*leader,*t))) continue;
            double score{};
            if (p.mode==4) {
                const BuildingTypeClass* final=nullptr;
                if (t->Fetch_RTTI()==RTTI_BUILDING) final=static_cast<BuildingClass*>(t)->Class;
                else if (t->Fetch_RTTI()==RTTI_UNIT) final=static_cast<UnitClass*>(t)->Class->DeploysInto;
                const auto* type=t->Techno_Type_Class();
                const int tier=final && final->IsConstructionYard ? 4:final && final->ToBuild==RTTI_UNITTYPE ? 3:
                    final && final->ToBuild!=RTTI_NONE ? 2:Phase3Rules::KeepsAlive(*type,!type->IsInsignificant && !type->DontScore) ? 1:0;
                score=double(tier)*1048576.-leader->Distance(t);
            } else {
                PH_CombatTargetV1 fact{};fact.distance=leader->Distance(t);
                const auto* type=t->Techno_Type_Class();fact.risk=type->Risk;fact.health=t->Strength;fact.maximum=type->MaxStrength;
                fact.special=type->SpecialThreatValue*Rule->TargetSpecialThreatCoefficientDefault;
                if (t->House && t->House->Enemy==leader->House->HeapID) fact.enemy_bonus=Rule->EnemyHouseThreatBonus;
                score=combat->score(&plan,&fact);
            }
            if (!target || score>best) {target=t;best=score;}
        }
    }
    if (!target) {
        for (auto* unit=team.Get_Member();unit;unit=unit->Member) if (unit->Team==&team && unit->TarCom) unit->Assign_Target(nullptr);
        return 2;
    }
    const Cell cell=target->Get_Cell();if (!Map.Is_Valid(cell) || cell==CELL_NONE) return 0;
    team.PatrolCell=1+cell.Y*MAP_CELL_W+cell.X;
    out=&Map[cell];return 1;
}
}
