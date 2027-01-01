// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_field_runtime.h"
#include "ai_assault.h"
#include "ai_field_api.h"
#include "rule_views.h"
#include "placement_forms.h"
#include "ai_defense_prediction.h"
#include "ai_frontline.h"
#include "yrpp_b_api.h"
#include "game/production_admission.h"
#include "game/ecs/assault_routes.h"
#include "game/ecs/callback_registration.h"
#include "bullettype.h"
#include "game/common_lifetime.h"
#include "dbgprint.h"
#include "game/debug_log.h"
#include "ai_task_diagnostics.inc"
#include "infantry.h"
#include "infatype.h"
#include "aircraft.h"
#include "airctype.h"
#include "houstype.h"
#include "mission.h"
#include "tiberium.h"
#include "game/ares_defence.h"
#include <set>
namespace GameExtensions::AIField {
#include "ai_commitments.inc"
namespace {
PH_FieldSettingsV1 config{};
std::map<std::pair<int,int>,std::vector<PH_GarrisonPlanV1>> plans;
std::map<int,std::set<FootClass*>> reserved;
std::map<int,int> supporting;
std::map<int,FootClass*> deploymentWork;
void InvalidateDeployment(const Coord&,const HouseClass*,int=0);
std::set<const TechnoTypeClass*> assaultRoster;
std::set<int> deployTypes;
std::map<int,double> spacing;
std::map<int,std::vector<int>> defenseFamilies;
bool defenseIdentitiesReady=false;
void PrepareDefenseIdentities();
void ClearDefensePrediction();
void RefreshDefenseCoverage(HouseClass&);
void DefenseCoverageChanged(const YR::Common::ObjectNotice&);
TechnoClass* ReactiveThreat(HouseClass&,bool&);
bool PredictedNearBase(const HouseClass&,const TechnoClass&,Coord* =nullptr);

std::map<std::pair<int,int>,std::map<int,BuildingClass*>> sameType;
std::map<int,std::pair<int,int>> indexedSites;
std::map<int,TechnoClass*> controllers;
std::map<int,BuildingClass*> repairHuts;
std::map<std::pair<int,int>,std::map<int,BuildingClass*>> refineryBins;
std::map<int,std::pair<int,int>> refineryKeys;
struct LowSpan {Cell from,to;};
std::vector<LowSpan> lowSpans;
void TrackFieldBuilding(BuildingClass& b,bool present) {
    const int id=b.Fetch_ID();repairHuts.erase(id);
    if (const auto old=refineryKeys.find(id);old!=refineryKeys.end()) {
        const auto group=refineryBins.find(old->second);
        if (group!=refineryBins.end()) {group->second.erase(id);if(group->second.empty())refineryBins.erase(group);}
        refineryKeys.erase(old);
    }
    if (!present || !b.House || !b.Class || !b.IsActive || b.IsInLimbo || b.Strength<=0) return;
    if (b.Class->IsBridgeRepairHut) repairHuts[id]=&b;
    if (b.Class->ResourceDestination) {
        const auto cell=b.Get_Cell();const auto key=std::make_pair(b.House->Fetch_ID(),int(cell.X)/16+int(cell.Y)/16*32);
        refineryBins[key][id]=&b;refineryKeys[id]=key;
    }
}
int terrainCursor=0,terrainFrame=-1,waterCells=0,landCells=0;
bool terrainRestore=false;
void RestoreTerrainFacts();
struct MapContext {int frame=-1;bool known=false,island=false;};
MapContext mapContext[32];
bool indexed{},observing{};
int budgetFrame=-1,scans{},submits{},pairs{},reports{};
const PhobosAIFieldV1* Service() {
    const auto* p=Lookup<PhobosAIFieldV1>(PH_AI_FIELD_SERVICE,2);
    return p && p->semantics==1 && p->settings && p->garrison && p->support_offer && p->support_review && p->arbitrate && p->assault_wave && p->type_options && p->map_weight ? p:nullptr;
}
bool Active(const HouseClass* h) {
    return h && h->Class && !h->IsDefeated && h->IsStarted && !h->Is_Human_Player() &&
        !h->Class->IsMultiplayPassive && Session.Type==GAME_SKIRMISH && Service();
}
bool Live(const TechnoClass* t) {
    return t && t->House && t->TClass && t->IsActive && t->Strength>0 && !t->DestructionSettled && !t->IsSinking;
}
void FrameBudget() {
    if (budgetFrame!=Frame) {budgetFrame=Frame;scans=config.scan;submits=config.submit;pairs=config.candidates;reports=2;}
}
void Trace(const FootClass* unit,int stage,int reason,int target,uint64_t task=0) {
    Diagnostics::Record(unit,stage,reason,target,task);
}

void Unreserve(FootClass& unit) {
    const auto& job=unit.AIJob;
    if (job.kind==2) {
        const auto it=reserved.find(job.target);
        if (it!=reserved.end()) {it->second.erase(&unit);if (it->second.empty()) reserved.erase(it);}
    } else if (job.kind==1) {
        const auto it=supporting.find(job.owner);
        if (it!=supporting.end() && !--it->second) supporting.erase(it);
    }
}
void Index() {
    if (indexed) return;
    indexed=true;
    if (terrainRestore) RestoreTerrainFacts();
    if (config.mode==2 && config.arbitrate) {
        commitments.clear();factoryOwners.clear();
        // Single post-swizzle rebuild, then lifecycle events keep this current.
        for (int i=0;i<Factories.Count();++i) if (auto* order=Factories[i]) TrackOrder(*order,true);
    }
    // Building identity/type index shares this single post-load rebuild.
    for (int i=0;i<Buildings.Count();++i) if (auto* b=Buildings[i];b) {
        TrackFieldBuilding(*b,true);if(b->CaptureManager) controllers[b->Fetch_ID()]=b;
    }
    for (int i=0;i<Buildings.Count();++i) if (auto* b=Buildings[i]; b && b->House && b->Class &&
        b->IsActive && !b->IsInLimbo && spacing.contains(b->Class->HeapID)) {
        const auto key=std::make_pair(b->House->Fetch_ID(),b->Class->HeapID);
        sameType[key][b->Fetch_ID()]=b;indexedSites[b->Fetch_ID()]=key;
    }
    // Saved jobs carry strong native identities; derived reverse occupancy
    // is rebuilt exactly once after swizzling. Ordinary ticks never scan Feet.
    for (int i=0;i<Feet.Count();++i) if (auto* f=Feet[i]; f) {
        if (f->CaptureManager) controllers[f->Fetch_ID()]=f;
        if (f->Team && f->Team->Get_Member()==f && f->Team->AISupport.active) ++supporting[f->Team->AISupport.owner];
        if (f->AIDeployment.active) deploymentWork[f->Fetch_ID()]=f;
        if (!f->AIJob.id) continue;
        if (f->AIJob.kind==2) reserved[f->AIJob.target].insert(f);
        else if (f->AIJob.kind==1) ++supporting[f->AIJob.owner];
    }
}
bool Idle(const FootClass& f) {
    if (!Live(&f) || f.IsInLimbo || f.IsInTransport || f.Transporter || f.Absorbed || f.Team ||
        (f.Deactivated || f.IsUnderEMP() || f.OperatorDeactivated || f.PowerDeactivated) || f.MindControlledBy || f.AIJob.id || f.TarCom || f.NavCom || f.MissionQueue!=MISSION_NONE) return false;
    const auto m=f.Get_Mission();return m==MISSION_NONE || m==MISSION_GUARD || m==MISSION_GUARD_AREA || m==MISSION_SLEEP;
}
bool Claim(FootClass& unit,int kind,TechnoClass& target,Coord protect) {
    auto* h=unit.House;
    if (!Active(h) || unit.AIJob.id || h->AIJobs.next==UINT64_MAX || !Live(&target)) return false;
    auto& j=unit.AIJob;const int cursor=j.cursor,epoch=j.assault_epoch;
    j={++h->AIJobs.next,kind,h->Fetch_ID(),Frame,Frame,target.Fetch_ID(),unit.Get_Coord().X,unit.Get_Coord().Y,
        protect.X,protect.Y,cursor,unit.Get_Coord().X,unit.Get_Coord().Y,epoch,0};
    unit.AITaskTarget=&target;
    if (kind==2) reserved[j.target].insert(&unit);else if (kind==1) ++supporting[j.owner];
    Trace(&unit,1,0,j.target);return true;
}
int Reserved(const BuildingClass& b,int type=-1) {
    const auto it=reserved.find(b.Fetch_ID());if (it==reserved.end()) return 0;
    if (type<0) return int(it->second.size());
    int count=0;
    // Only this building's reservations, at most its occupant capacity.
    for (const auto* f:it->second) if (f && f->TClass && f->TClass->Fetch_Heap_ID()==type) ++count;
    return count;
}
int Occupants(const BuildingClass& b,int type=-1) {
    if (b.Class->Bunker) return b.BunkerLinkedItem && (type<0 || b.BunkerLinkedItem->TClass->Fetch_Heap_ID()==type) ? 1:0;
    if (type<0) return b.Occupants.Count();
    int count=0;for (int i=0;i<b.Occupants.Count();++i)
        if (b.Occupants[i] && b.Occupants[i]->TClass->Fetch_Heap_ID()==type) ++count;
    return count;
}
bool Site(const BuildingClass& b,const HouseClass& h) {
    return Live(&b) && b.House==&h && !b.IsInLimbo && b.IsDown && b.Class &&
        (b.Class->CanBeOccupied || b.Class->Bunker) && !b.MindControlledBy &&
        b.CurrentMission!=MISSION_CONSTRUCTION && b.CurrentMission!=MISSION_DECONSTRUCTION &&
        b.MissionQueue!=MISSION_DECONSTRUCTION && !b.Deactivated && !b.IsUnderEMP() && !b.OperatorDeactivated && !b.PowerDeactivated;
}
const PH_GarrisonPlanV1* Plan(const BuildingClass& b) {
    if (!b.House || !b.House->Class || !b.Class) return nullptr;
    const auto it=plans.find({b.Class->HeapID,b.House->Class->HeapID});
    if (it==plans.end()) return nullptr;
    const auto& jobs=b.House->AIJobs;
    const PH_GarrisonPlanV1* best=nullptr;
    int rank=-1;
    double score=-1.;
    const int inside=Occupants(b),incoming=Reserved(b);
    for (const auto& p:it->second) {
        if (!p.allowed || !p.roles) continue;
        int matches=0;
        bool compatible=true;
        for (int i=0;i<p.count;++i) {
            const auto entry=p.entries[i];
            const int have=Occupants(b,entry.type)+Reserved(b,entry.type);
            if (have>entry.count) {compatible=false;break;}
            matches+=have;
            if (have<entry.count) {
                const auto* unit=b.Class->Bunker ? static_cast<TechnoTypeClass*>(UnitTypes[entry.type]):
                    static_cast<TechnoTypeClass*>(InfantryTypes[entry.type]);
                if (!unit || (!YR::Common::Active(*b.House,YR::Common::TypeKey::From(*unit)) &&
                        b.House->Can_Build(unit,false,false)<=0)) {compatible=false;break;}
            }
        }
        // Keep an assigned roster stable. Orders reserve capacity, but do
        // not contribute to defensive coverage until they actually arrive.
        if (!compatible || matches!=inside+incoming) continue;
        const int state=incoming ? 3:inside==p.total ? 2:1;
        double need=0.;
        for (int i=0;i<3;++i) if (p.roles&(1<<i)) {
            const bool recent=jobs.hits[i] && unsigned(Frame)-unsigned(jobs.recent[i])<1800;
            need+=(1.+(recent ? 1.+jobs.hits[i]*.125:0.))/(1.+jobs.coverage[i]);
        }
        if (!best || state>rank || (state==rank && (need>score || (need==score && p.priority>best->priority)))) {
            best=&p;rank=state;score=need;
        }
    }
    return best;
}
bool Needs(const BuildingClass& b,const PH_GarrisonPlanV1& p,int type) {
    if (Occupants(b)+Reserved(b)>=(b.Class->Bunker ? 1:b.Class->MaxNumberOccupants)) return false;
    for (int i=0;i<p.count;++i) if (p.entries[i].type==type)
        return Occupants(b,type)+Reserved(b,type)<p.entries[i].count;
    return false;
}
struct CompileContext {int country;std::vector<PH_GarrisonPlanV1>* plans;};
int32_t __cdecl ResolveUnit(void*,const char* id,int32_t tank) {
    if (tank) {
        const int index=int(UnitTypeClass::From_Name(id));
        return unsigned(index)<unsigned(UnitTypes.Count()) && UnitTypes[index] && UnitTypes[index]->Bunkerable ? index:-1;
    }
    const int index=int(InfantryTypeClass::From_Name(id));
    return unsigned(index)<unsigned(InfantryTypes.Count()) && InfantryTypes[index] && InfantryTypes[index]->Occupier ? index:-1;
}
int32_t __cdecl ResolveCountry(void* ctx,const char* id) {
    const int index=int(HouseTypeClass::From_Name(id));
    return unsigned(index)>=unsigned(HouseTypes.Count()) ? -1:int(index==static_cast<CompileContext*>(ctx)->country);
}
int32_t __cdecl AddPlan(void* ctx,const PH_GarrisonPlanV1* p) {
    if (!ctx || !p || p->count<1 || p->count>64 || p->total<1) return 0;
    static_cast<CompileContext*>(ctx)->plans->push_back(*p);return 1;
}
void Notice(const YR::Common::ObjectNotice& n) noexcept {
    DefenseCoverageChanged(n);
    if (n.event!=YR::Common::ObjectEvent::Removed && indexed) {
        const auto changed=YR::Common::Resolve(n.subject);
        if (changed.object) InvalidateDeployment(changed.object->Get_Coord(),changed.object->House,n.subject.id);
    }
    if (n.event==YR::Common::ObjectEvent::Removed || n.event==YR::Common::ObjectEvent::LeftWorld ||
        n.event==YR::Common::ObjectEvent::OwnerChanged) deploymentWork.erase(n.subject.id);
    controllers.erase(n.subject.id);
    if (n.event!=YR::Common::ObjectEvent::Removed && n.event!=YR::Common::ObjectEvent::LeftWorld && indexed) {
        const auto current=YR::Common::Resolve(n.subject);
        if (current.object && current.object->CaptureManager)
            controllers[n.subject.id]=const_cast<TechnoClass*>(current.object);
    }
    if (n.subject.kind==RTTI_BUILDING) {
        if (indexed) {
            const auto current=YR::Common::Resolve(n.subject);
            if (current.object) TrackFieldBuilding(*static_cast<BuildingClass*>(const_cast<TechnoClass*>(current.object)),
                n.event!=YR::Common::ObjectEvent::Removed && n.event!=YR::Common::ObjectEvent::LeftWorld);
            else {
                repairHuts.erase(n.subject.id);
                if (const auto old=refineryKeys.find(n.subject.id);old!=refineryKeys.end()) {
                    const auto group=refineryBins.find(old->second);
                    if(group!=refineryBins.end()) {group->second.erase(n.subject.id);if(group->second.empty())refineryBins.erase(group);}
                    refineryKeys.erase(old);
                }
            }
        }
        const auto old=indexedSites.find(n.subject.id);
        if (old!=indexedSites.end()) {
            const auto group=sameType.find(old->second);
            if (group!=sameType.end()) {group->second.erase(n.subject.id);if (group->second.empty()) sameType.erase(group);}
            indexedSites.erase(old);
        }
        if (n.event!=YR::Common::ObjectEvent::Removed && n.event!=YR::Common::ObjectEvent::LeftWorld && indexed) {
            const auto object=YR::Common::Resolve(n.subject);
            if (object.object && object.object->Fetch_RTTI()==RTTI_BUILDING) {
                auto* b=static_cast<BuildingClass*>(const_cast<TechnoClass*>(object.object));
                if (b->House && b->Class && !b->IsInLimbo && spacing.contains(b->Class->HeapID)) {
                    const auto key=std::make_pair(b->House->Fetch_ID(),b->Class->HeapID);
                    sameType[key][b->Fetch_ID()]=b;indexedSites[b->Fetch_ID()]=key;
                }
            }
        }
        return;
    }
    if (n.event!=YR::Common::ObjectEvent::OwnerChanged && n.event!=YR::Common::ObjectEvent::LeftWorld) return;
    const auto object=YR::Common::Resolve(n.subject);
    if (object.object && object.object->Is_Foot()) {
        auto& unit=*static_cast<FootClass*>(const_cast<TechnoClass*>(object.object));
        if (unit.AIJob.id) Diagnostics::Record(&unit,3,n.event==YR::Common::ObjectEvent::OwnerChanged ? 19:18,unit.AIJob.target);
        Retire(unit);
    }
}
}
void Clear() {
    Diagnostics::Clear();
    defenseFamilies.clear();defenseIdentitiesReady=false;ClearDefensePrediction();
    if (observing) YR::Common::StopObservingSimulationObjects(19,Notice);
    commitments.clear();factoryOwners.clear();
    observing=false;config={};plans.clear();reserved.clear();supporting.clear();deploymentWork.clear();assaultRoster.clear();deployTypes.clear();spacing.clear();sameType.clear();indexedSites.clear();controllers.clear();repairHuts.clear();refineryBins.clear();refineryKeys.clear();lowSpans.clear();
    indexed=false;terrainRestore=false;budgetFrame=-1;terrainCursor=0;terrainFrame=-1;waterCells=landCells=0;
    for (auto& context:mapContext) context={};
}
void Configure(CCINIClass* map,bool restoring) {
    Clear();terrainRestore=restoring;const auto* api=Service();if (!api) return;
    ConfigView cfg(map,nullptr);if (api->settings(&cfg,&config)!=1) {config={};return;}
    if (config.mode<0 || config.mode>2) {config={};return;}
    if (config.diagnostics || config.trace) YR::DebugLog::Start();
    Diagnostics::Configure(config.diagnostics!=0,config.trace!=0);
    observing=YR::Common::ObserveSimulationObjects(19,Notice);
    for (int i=0;i<TaskForces.Count();++i) if (auto* force=TaskForces[i])
        for (int n=0;n<(std::min)(int(MAX_TEAM_CLASSCOUNT),force->ClassCount);++n)
            if (force->Members[n].Class && force->Members[n].Quantity>0) assaultRoster.insert(force->Members[n].Class);
    for (int i=0;i<BuildingTypes.Count();++i) if (BuildingTypes[i]) {
        double gap=0;int deploy=0;api->type_options(&cfg,BuildingTypes[i]->Name(),&gap,&deploy);
        if (gap>0) spacing.emplace(i,gap);
    }
    for (int i=0;i<InfantryTypes.Count();++i) if (InfantryTypes[i]) {
        double gap=0;int deploy=0;api->type_options(&cfg,InfantryTypes[i]->Name(),&gap,&deploy);
        if (deploy) deployTypes.insert(i);
    }
    if (!config.garrison) return;
    // Configuration-time cartesian product is restricted to configured
    // occupiable types and actual countries. It resolves each plan once.
    for (int i=0;i<BuildingTypes.Count();++i) {
        const auto* type=BuildingTypes[i];if (!type || (!type->CanBeOccupied && !type->Bunker)) continue;
        for (int country=0;country<HouseTypes.Count();++country) {
            std::vector<PH_GarrisonPlanV1> compiled;CompileContext context{country,&compiled};
            if (api->garrison(&cfg,type->Name(),type->Bunker,type->Bunker ? 1:type->MaxNumberOccupants,
                &context,ResolveUnit,ResolveCountry,AddPlan)>0 && !compiled.empty())
                plans.emplace(std::make_pair(i,country),std::move(compiled));
        }
    }
}
void Retire(FootClass& unit) {
    deploymentWork.erase(unit.Fetch_ID());unit.AIDeployment={};unit.AIDeployNext=nullptr;
    if (!unit.AIJob.id) return;
    if (indexed) Unreserve(unit);
    const int cursor=unit.AIJob.cursor,epoch=unit.AIJob.assault_epoch;
    unit.AIJob={};unit.AIJob.cursor=cursor;unit.AIJob.assault_epoch=epoch;unit.AITaskTarget=nullptr;
}
void Damaged(TechnoClass& victim,TechnoClass* attacker) {
    if (config.mode!=2 || (!config.support && !config.reactive && !config.garrison) || !Active(victim.House) || !Live(attacker) ||
        victim.House->Is_Ally(attacker->House) || attacker==&victim) return;
    auto& h=*victim.House;
    if (config.garrison) {
        const int role=attacker->In_Air() ? 0:attacker->Fetch_RTTI()==RTTI_INFANTRY ? 1:2;
        auto& j=h.AIJobs;
        j.hits[role]=unsigned(Frame)-unsigned(j.recent[role])<1800 ? (std::min)(32,j.hits[role]+1):1;
        j.recent[role]=Frame;
    }
    h.AIAttacker=attacker;h.AIVictim=&victim;
    h.AIJobs.incident_frame=Frame;h.AIJobs.protect_x=victim.Get_Coord().X;h.AIJobs.protect_y=victim.Get_Coord().Y;
}
#include "ai_arbitration.inc"
static void SnapshotSupport(FootClass& unit,int team) {
    unit.AISupport={team,unit.House->Fetch_ID(),int(unit.Get_Mission()),int(unit.MissionQueue)};
    unit.AISupportTarget=unit.TarCom;unit.AISupportDestination=unit.NavCom;
}
static void ClearSupport(FootClass& unit) {
    unit.AISupport={};unit.AISupportTarget=nullptr;unit.AISupportDestination=nullptr;
}
static void RestoreSupport(FootClass& unit,int team,bool restore) {
    if (unit.AISupport.team!=team) return;
    const auto saved=unit.AISupport;
    if (!restore || !Live(&unit) || !unit.House || unit.House->Fetch_ID()!=saved.owner || unit.MindControlledBy ||
        unit.IsInLimbo || unit.IsInTransport || unit.Transporter) {ClearSupport(unit);return;}
    unit.Assign_Target(unit.AISupportTarget);unit.Assign_Destination(unit.AISupportDestination);
    ClearSupport(unit);unit.Set_Mission(MissionType(saved.mission));unit.MissionQueue=MissionType(saved.queue);
}
static void Release(FootClass& unit,int reason,bool stop) {
    Trace(&unit,3,reason,unit.AIJob.target);
    if (stop && unit.AITaskTarget) {
        if (unit.TarCom==unit.AITaskTarget) unit.Assign_Target(nullptr);
        if (unit.NavCom==unit.AITaskTarget) unit.Assign_Destination(nullptr);
    }
    Retire(unit);
}
static void SendDefender(FootClass& unit,BuildingClass& site) {
    auto& job=unit.AIJob;
    job.garrisonIssued=1;
    const auto id=job.id;
    const YR::ECS::CallbackRegistration token(unit,TargetTracker);
    Trace(&unit,2,0,job.target);
    unit.Assign_Destination(&site,true);
    if (!token.Current(TargetTracker) || job.id!=id || unit.AITaskTarget!=&site) return;
    unit.QueueMission(unit.Fetch_RTTI()==RTTI_INFANTRY ? MISSION_CAPTURE:MISSION_ENTER,true);
}
static bool Maintain(FootClass& unit) {
    auto& j=unit.AIJob;if (!j.id) return false;
    if (!Active(unit.House) || unit.House->Fetch_ID()!=j.owner || unit.Team || !Live(&unit) || unit.MindControlledBy) {
        ClearSupport(unit);Release(unit,1,false);return false;
    }
    const auto position=unit.Get_Coord();
    if (j.last_x!=position.X || j.last_y!=position.Y) {j.last_x=position.X;j.last_y=position.Y;j.progress=Frame;}
    if (j.kind==3) {
        const int64_t dx=int64_t(position.X)-j.home_x,dy=int64_t(position.Y)-j.home_y;
        if (Frame-j.started>=600 || dx*dx+dy*dy<=int64_t(3*CELL_LEPTON_W)*(3*CELL_LEPTON_W)) {
            unit.Assign_Destination(nullptr);RestoreSupport(unit,-1,true);Release(unit,2,false);return false;
        }
        if (!unit.NavCom || unit.TarCom) {Release(unit,3,false);return false;}
        return true;
    }
    auto* target=unit.AITaskTarget;
    if (j.kind==2) {
        auto* b=target && target->Fetch_RTTI()==RTTI_BUILDING ? static_cast<BuildingClass*>(target):nullptr;
        if (!b || !Site(*b,*unit.House) || target->Fetch_ID()!=j.target) {
            Release(unit,4,true);return false;
        }
        bool arrived=b->BunkerLinkedItem==&unit || (unit.IsInLimbo && unit.Transporter==b);
        if (!arrived && unit.IsInLimbo && unit.Fetch_RTTI()==RTTI_INFANTRY) {
            // Garrisoned infantry are stored in the local roster rather than
            // in a transport's passenger list. Only inspect this site's seats.
            for (int i=0;i<b->Occupants.Count();++i) if (b->Occupants[i]==&unit) {arrived=true;break;}
        }
        if (arrived) {Release(unit,5,false);return false;}
        // A factory owns the paid unit while fabricating or waiting for the
        // door. Its exit waypoint is not an order overriding the garrison.
        if (unit.IsInLimbo) {j.progress=Frame;return true;}
        if (Frame-j.progress>=1800) {Release(unit,4,true);return false;}
        if (!j.garrisonIssued) {
            if (!unit.HasAnyLink()) SendDefender(unit,*b);
            return true;
        }
        const auto mission=unit.Fetch_RTTI()==RTTI_INFANTRY ? MISSION_CAPTURE:MISSION_ENTER;
        if (unit.NavCom!=b || (unit.Get_Mission()!=mission && unit.MissionQueue!=mission)) {
            Release(unit,6,false);return false;
        }
        return true;
    }
    if (j.kind==4) {
        if (!Live(target) || unit.House->Is_Ally(target->House)) {Release(unit,12,true);return false;}
        if (unit.NavCom && Frame-j.started<360) {
            const int64_t dx=int64_t(position.X)-j.protect_x,dy=int64_t(position.Y)-j.protect_y;
            if (dx*dx+dy*dy>int64_t(3*CELL_LEPTON_W)*(3*CELL_LEPTON_W)) return true;
        }
        unit.Assign_Destination(nullptr);unit.Assign_Target(target);unit.QueueMission(MISSION_ATTACK,false);
        Release(unit,13,false);return false;
    }
    if (j.kind==1) {
        const bool live=Live(target) && !target->IsInLimbo && !unit.House->Is_Ally(target->House);
        const auto point=live ? target->Get_Coord():position;
        const auto* type=unit.Techno_Type_Class();
        const int slot=live ? unit.What_Weapon_Should_I_Use(target):-1;
        const auto* data=slot>=0 ? unit.Get_Class_Weapon_Data(slot):nullptr;
        const bool range=live && data && data->Weapon && unit.Distance(target)<=data->Weapon->Range;
        const PH_SupportOrderV1 order{j.protect_x,j.protect_y,j.home_x,j.home_y,position.X,position.Y,point.X,point.Y,
            Frame,j.started,1,int(unit.TarCom==target),int(live),int(range),int(type && type->Naval),int(unit.In_Air())};
        const int action=Service()->support_review(&config,&order,unit.House->AIAttacker==target &&
            Frame-unit.House->AIJobs.incident_frame<=config.quiet);
        if (action==0) return true;
        if (action==1 || (unit.TarCom && unit.TarCom!=target)) {ClearSupport(unit);Release(unit,7,false);return false;}
        if (unit.TarCom==target) unit.Assign_Target(nullptr);
        if (action==2 || action==4 || unit.Fetch_RTTI()==RTTI_AIRCRAFT) {RestoreSupport(unit,-1,true);Release(unit,8,false);return false;}
        if (indexed) Unreserve(unit);j.kind=3;j.started=Frame;unit.AITaskTarget=nullptr;
        const Cell home=Coord(j.home_x,j.home_y,0).As_Cell();
        if (Map.Is_Valid(home)) {unit.Assign_Destination(&Map[home]);unit.QueueMission(MISSION_MOVE,false);return true;}
        Release(unit,9,false);return false;
    }
    return true;
}
static bool Support(FootClass& unit) {
    auto& h=*unit.House;auto* attacker=h.AIAttacker;auto* victim=h.AIVictim;
    if (!config.support || !Live(attacker) || !victim || h.Is_Ally(attacker->House) || attacker->IsInLimbo ||
        Frame<h.AIJobs.incident_frame || Frame-h.AIJobs.incident_frame>config.quiet) return false;
    const auto* type=unit.Techno_Type_Class();
    if (!type || type->ResourceGatherer || type->DeploysInto ||
        (unit.Fetch_RTTI()==RTTI_INFANTRY && static_cast<InfantryClass&>(unit).Class->IsEngineer)) return false;
    const auto protect=Coord(h.AIJobs.protect_x,h.AIJobs.protect_y,0),pos=unit.Get_Coord(),target=attacker->Get_Coord();
    const int64_t dx=int64_t(pos.X)-protect.X,dy=int64_t(pos.Y)-protect.Y;
    const int radius=(type->Naval ? config.naval_radius:config.radius)*CELL_LEPTON_W;
    if (dx*dx+dy*dy>int64_t(radius)*radius || !TeamCombatOrders::CanAttack(unit,*attacker)) return false;
    const bool visible=attacker->IsDiscoveredByComputer && (attacker->Cloak!=CLOAKED || Map[attacker->Get_Cell()].Is_Sensed(h.HeapID));
    const PH_SupportIncidentV1 incident{protect.X,protect.Y,target.X,target.Y,Frame,h.AIJobs.incident_frame,
        1,1,int(visible),int(Live(victim)),int(victim->House==&h),int(type->Naval),int(visible),
        int(victim->In_Air()!=attacker->In_Air())};
    const int slot=unit.What_Weapon_Should_I_Use(attacker);const auto* weapon=slot>=0 ? unit.Get_Class_Weapon_Data(slot):nullptr;
    const bool range=weapon && weapon->Weapon && unit.Distance(attacker)<=weapon->Weapon->Range;
    const auto it=supporting.find(h.Fetch_ID());const int assigned=it==supporting.end() ? 0:it->second;
    if (Service()->support_offer(&config,&incident,assigned,1,range)!=1 || !Claim(unit,1,*attacker,protect)) return false;
    SnapshotSupport(unit,-1);unit.Assign_Target(attacker);unit.QueueMission(MISSION_ATTACK,false);return true;
}
static bool Stock(FootClass& unit) {
    if (!config.garrison || (unit.Fetch_RTTI()!=RTTI_INFANTRY && unit.Fetch_RTTI()!=RTTI_UNIT)) return false;
    const auto* own=unit.Techno_Type_Class();if (!own) return false;
    auto& h=*unit.House;auto& cursor=unit.AIJob.cursor;
    const bool tank=unit.Fetch_RTTI()==RTTI_UNIT;
    const int count=tank ? h.Bunkers.Count():h.Occupiables.Count();if (!count) return false;
    for (int n=0;n<(std::min)(count,4);++n) {
        const int ordinal=cursor++%count;
        auto* b=tank ? h.Bunkers[ordinal]:h.Occupiables[ordinal];if (cursor>=count) cursor%=count;
        if (!b || !Site(*b,h)) continue;
        const auto from=unit.Get_Cell(),to=b->Get_Cell();
        if (std::abs(int(from.X)-to.X)+std::abs(int(from.Y)-to.Y)>20) continue;
        const auto* plan=Plan(*b);if (!plan || !Needs(*b,*plan,own->Fetch_Heap_ID())) continue;
        if (unit.Fetch_RTTI()==RTTI_INFANTRY ? !static_cast<InfantryClass&>(unit).Class->Occupier:!own->Bunkerable) continue;
        const auto zone=Map.Get_Cell_Zone(&from,own->MZone,unit.IsOnBridge);
        if (zone>=0 && Map.Get_Cell_Zone(&to,own->MZone,b->IsOnBridge)!=zone) continue;
        if (!Claim(unit,2,*b,b->Get_Coord())) continue;
        SendDefender(unit,*b);return true;
    }
    return false;
}
namespace {
static bool Assault(FootClass&);
static void CombatDeploy(FootClass&);
static void ScanMap();
static void Reactive(HouseClass&);
}
void FootTick(FootClass& unit) {
    Diagnostics::Flush();
    if (config.mode==2 && config.combat_deploy && unit.House) {
        auto& seen=unit.AIDeployMotion;const auto current=unit.Get_Coord();const int owner=unit.House->Fetch_ID();
        if (!seen.valid || seen.x!=current.X || seen.y!=current.Y || seen.z!=current.Z || seen.owner!=owner || seen.air!=int(unit.In_Air())) {
            if (!unit.In_Air()) {
                if(seen.valid) InvalidateDeployment(Coord(seen.x,seen.y,0),unit.House,unit.Fetch_ID());
                InvalidateDeployment(current,unit.House,unit.Fetch_ID());
            }
            seen={current.X,current.Y,current.Z,owner,int(unit.In_Air()),1};
        }
    }
    ObserveDefenseMotion(unit);
    if (!config.mode || !Service()) return;
    if (!observing) observing=YR::Common::ObserveSimulationObjects(19,Notice);
    Index();FrameBudget();ScanMap();
    if (!unit.AIJob.id && unit.AISupport.team==-1) RestoreSupport(unit,-1,true);
    CombatDeploy(unit);
    if (unit.AIJob.id) {if (((unsigned(Frame)+unsigned(unit.Fetch_ID()))&7u)==0) Maintain(unit);return;}
    if (!Active(unit.House) || unit.IsInLimbo || !scans || config.interval<1 ||
        (unsigned(Frame)+unsigned(unit.Fetch_ID()))%unsigned(config.interval)) return;
    const unsigned roster=(std::max)(1,Feet.Count());
    if ((unsigned(Frame/config.interval)+unsigned(unit.Fetch_ID()))%roster>=unsigned(config.scan)) return;
    --scans;
    if (config.mode==1) {Trace(&unit,0,0,unit.TarCom ? unit.TarCom->Fetch_ID():-1);return;}
    if (!Idle(unit)) return;
    if (!Support(unit) && !Stock(unit)) Assault(unit);
}
FootClass* StartDefender(BuildingClass& producer,const TechnoTypeClass& type) {
    auto* house=producer.House;
    const auto category=type.Fetch_RTTI();
    if (!house || house->Is_Human_Player() || !house->IsStarted || !producer.Class ||
        producer.Class->ToBuild!=category || producer.Factory || producer.IsInLimbo || !producer.IsActive ||
        producer.Strength<=0 || producer.Deactivated || producer.MissionQueue==MISSION_DECONSTRUCTION ||
        producer.MissionQueue==MISSION_CONSTRUCTION || type.Naval ||
        (category!=RTTI_INFANTRYTYPE && category!=RTTI_UNITTYPE)) return nullptr;
    auto** lane=house->AI_Production_Slot(category,false);
    const bool tank=category==RTTI_UNITTYPE;
    if (!lane || *lane || (tank ? house->BuildUnit!=UNIT_NONE : house->BuildInfantry!=INFANTRY_NONE) ||
        house->Factory_Producing_This(&type)) return nullptr;

    // A garrison request is one ordinary production offer. Starting a
    // separate player/sidebar queue here buys the same defender twice.
    const YR::ECS::CallbackRegistration token(producer,TargetTracker);
    if (tank) house->BuildUnit=UnitType(type.Fetch_Heap_ID());
    else house->BuildInfantry=InfantryType(type.Fetch_Heap_ID());
    producer.Factory_AI();
    auto* f=token.Current(TargetTracker) && producer.House==house ? producer.Factory : nullptr;
    auto* object=f ? f->Get_Object() : nullptr;
    const bool accepted=object && object->House==house && object->TClass==&type && object->Is_Foot();
    // A parallel producer must not pick up this same one-off request.
    if (!accepted || *lane!=f) house->Clear_AI_Mobile_Request(&type);
    return accepted ? static_cast<FootClass*>(object) : nullptr;
}
void HouseTick(HouseClass& h) {
    Diagnostics::Flush();
    if (config.mode==2 && h.AIJobs.repairTask) {
        auto& j=h.AIJobs;
        const auto* slot=TargetTracker.Find_Index(j.repairTarget);
        auto* b=slot && slot->Data && slot->Data->Fetch_RTTI()==RTTI_BUILDING ?
            static_cast<BuildingClass*>(slot->Data):nullptr;
        if (!b || b->House!=&h || !b->IsRepairing || b->IsInLimbo) {j.repairTask=0;j.repairTarget=0;}
    }
    Reactive(h);
    if (config.mode!=2 || !config.garrison || !Active(&h) || Frame-h.AIJobs.garrison_frame<150) return;
    Index();FrameBudget();const int count=h.Occupiables.Count()+h.Bunkers.Count();if (!count) return;
    auto& survey=h.AIJobs;
    if (survey.sampled>=count) {
        for (int i=0;i<3;++i) {survey.coverage[i]=survey.survey[i];survey.survey[i]=0;}
        survey.sampled=0;
    }
    ++survey.sampled;
    const int index=h.AIJobs.garrison_cursor++%count;
    if (h.AIJobs.garrison_cursor>=count) h.AIJobs.garrison_cursor%=count;
    auto* b=index<h.Occupiables.Count() ? h.Occupiables[index]:h.Bunkers[index-h.Occupiables.Count()];
    if (!b || !Site(*b,h)) return;
    const auto* plan=Plan(*b);if (!plan) return;
    if (Occupants(*b)==plan->total) {
        for (int i=0;i<3;++i) if (plan->roles&(1<<i)) ++survey.survey[i];
        return;
    }
    for (int i=0;i<plan->count;++i) {
        const auto entry=plan->entries[i];if (!Needs(*b,*plan,entry.type)) continue;
        const bool tank=b->Class->Bunker;
        const auto* type=tank ? static_cast<TechnoTypeClass*>(UnitTypes[entry.type]):static_cast<TechnoTypeClass*>(InfantryTypes[entry.type]);
        const int lane=tank ? 3:1;
        if (!type || h.AIProduction[lane] || (tank ? h.BuildUnit!=UNIT_NONE:h.BuildInfantry!=INFANTRY_NONE) ||
            h.Can_Build(type,false,false)<=0 || !Budget(h,3,(std::max)(0,type->Cost_Of(&h)),0,false,(plan->roles&1)!=0,b->Fetch_ID())) return;
        const YR::ECS::CallbackRegistration target(*b,TargetTracker);
        auto* producer=type->Who_Can_Build_Me(false,true,true,&h);
        auto* product=producer ? StartDefender(*producer,*type) : nullptr;
        Receipt(h,3,product!=nullptr);
        if (!target.Current(TargetTracker)) return;
        if (!product) {Trace(nullptr,4,int(PROD_CANT),b->Fetch_ID());return;}
        if (Site(*b,h) && Claim(*product,2,*b,b->Get_Coord())) {
            h.AIJobs.garrison_frame=Frame;Trace(product,4,0,b->Fetch_ID());
        }
        return;
    }
}
}

namespace GameExtensions::AIField {
bool PlanningBudget(HouseClass& h,int cost,int startup) {
    return config.mode!=2 || !config.arbitrate || Budget(h,2,cost,startup,true);
}
void FactoryChanged(FactoryClass& f,int reason) {
    if (!config.mode) return;
    if (indexed && config.mode==2 && config.arbitrate) TrackOrder(f,reason==YR_B_ASSIGNED || reason==YR_B_REPLACED);
    if (reason==YR_B_ASSIGNED) {
        auto* h=f.Get_House();
        if (Active(h) && f.Get_Object() && !f.AITaskID && h->AIJobs.next!=UINT64_MAX) {
            f.AITaskID=++h->AIJobs.next;f.AITaskStarted=Frame;
            Trace(nullptr,10,f.Fetch_ID(),f.Get_Object()->Fetch_ID(),f.AITaskID);
        }
    } else {const auto task=f.AITaskID;f.AITaskID=0;f.AITaskStarted=0;Trace(nullptr,11,reason,f.Fetch_ID(),task);}
}
}

namespace GameExtensions::AIField {
namespace {
void RecordLowSpan(const CellClass& cell) {
        // Low bridges are overlay spans and are absent from ZoneConnections.
        // Record one shore pair per span during the existing bounded map pass.
        const Cell here=cell.CellID;
        const int lowOverlay=int(cell.Overlay);
        const bool wood=lowOverlay>=int(OVERLAY_LOWBRIDGE_FIRST) && lowOverlay<=int(OVERLAY_LOWBRIDGE_LAST);
        const bool concrete=lowOverlay>=int(OVERLAY_LOWBRIDGE2_01) && lowOverlay<=232;
        if (wood || concrete) {
            const int overlay=int(cell.Overlay);
            const bool horizontal=concrete ? ((overlay>=205 && overlay<=213) ||
                (overlay>=223 && overlay<=226) || overlay==231) :
                ((overlay>=OVERLAY_LOWBRIDGE_01 && overlay<=OVERLAY_LOWBRIDGE_09) ||
                (overlay>=OVERLAY_LOWBRIDGE_19 && overlay<=OVERLAY_LOWBRIDGE_22) || overlay==OVERLAY_LOWBRIDGE_27);
            const Cell step=horizontal ? Cell(1,0):Cell(0,1);
            const auto bridge=[&](Cell c) {
                if(!Map.Is_Valid(c)) return false;const int value=int(Map[c].Overlay);
                return concrete ? value>=int(OVERLAY_LOWBRIDGE2_01) && value<=232 :
                    value>=int(OVERLAY_LOWBRIDGE_FIRST) && value<=int(OVERLAY_LOWBRIDGE_LAST);
            };
            if (!bridge(here-step)) {
                Cell last=here;int length=0;
                while (length++<MAP_CELL_W && bridge(last+step)) last+=step;
                if (length<MAP_CELL_W) lowSpans.push_back({here-step,last+step});
            }
        }
}
void RestoreTerrainFacts() {
    terrainRestore=false;
    if (!Houses.Count() || !Houses[0]) return;
    const auto& saved=Houses[0]->AIJobs;
    terrainCursor=(std::clamp)(saved.map_cursor,0,Map.Array.Length());
    waterCells=saved.map_water;landCells=saved.map_land;terrainFrame=saved.map_frame;
    // Low-span edges are derived references. Rebuild the saved prefix once,
    // preserving both a partially completed survey and the next frame budget.
    for (int i=0;i<terrainCursor;++i) if (const auto* cell=Map.Array[i];cell && Map.In_Radar(cell->CellID)) RecordLowSpan(*cell);
}
static void ScanMap() {
    if (!config.map_adapt || terrainFrame==Frame || terrainCursor>=Map.Array.Length()) return;
    terrainFrame=Frame;
    // Terrain facts once per scenario, bounded at 256 cells per frame.
    // Connectivity below reads the live zone graph, including bridges.
    for (int n=0;n<256 && terrainCursor<Map.Array.Length();++n) {
        const auto* cell=Map.Array[terrainCursor++];if (!cell || !Map.In_Radar(cell->CellID)) continue;
        RecordLowSpan(*cell);
        if (cell->Land_Type()==LAND_WATER) ++waterCells;
        else if (cell->Is_Clear_To_Move(SPEED_TRACK,true,true,-1,MZONE_NORMAL,-1,false)) ++landCells;
    }
    if (Houses.Count() && Houses[0]) {
        auto& saved=Houses[0]->AIJobs;saved.map_cursor=terrainCursor;saved.map_water=waterCells;
        saved.map_land=landCells;saved.map_frame=terrainFrame;
    }
}
int NearZone(Cell center,bool bridge=false) {
    for (int r=0;r<=5;++r) for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
        if (r && std::abs(x)!=r && std::abs(y)!=r) continue;
        const Cell at=center+Cell(x,y);if (!Map.Is_Valid(at) || !Map.In_Radar(at)) continue;
        if (Map[at].Is_Clear_To_Move(SPEED_TRACK,true,true,-1,MZONE_NORMAL,-1,false)) {
            const int zone=Map.Get_Cell_Zone(&at,MZONE_NORMAL,bridge);if (zone>0) return zone;
        }
    }
    return -1;
}
bool RepairableSpan(Cell from,Cell to) {
    // Only repair huts from lifecycle-maintained buildings, never all objects.
    // A hut must retain native engineer repair eligibility and a repairable span.
    for (const auto& [id,hut]:repairHuts) {
        if (!Live(hut) || hut->IsInLimbo || hut->IsStrange() || !hut->Class->IsBridgeRepairHut ||
            !(hut->Class->IsRepairable || AresDefence::Repairable(*hut->Class))) continue;
        const Cell at=hut->Center_Coord().As_Cell();
        if (at.X<2 || at.Y<2 || at.X>=MAP_CELL_W-2 || at.Y>=MAP_CELL_H-2) continue;
        const int minx=(std::min)(int(from.X),int(to.X))-3,maxx=(std::max)(int(from.X),int(to.X))+3;
        const int miny=(std::min)(int(from.Y),int(to.Y))-3,maxy=(std::max)(int(from.Y),int(to.Y))+3;
        if (at.X<minx || at.X>maxx || at.Y<miny || at.Y>maxy || !Map.Can_Repair_Bridge(at)) continue;
        return true;
    }
    return false;
}
bool PotentialRoute(int source,int destination) {
    if (source==destination) return true;
    std::map<int,std::vector<int>> edges;
    const auto add=[&](Cell from,Cell to,bool passable) {
        if (!passable && !RepairableSpan(from,to)) return;
        const int a=NearZone(from,true),b=NearZone(to,true);
        if (a>0 && b>0 && a!=b) {edges[a].push_back(b);edges[b].push_back(a);}
    };
    // A destroyed bridge is potential only if its real hut can repair it.
    for (int i=0;i<Map.ZoneConnections.Count();++i) {
        const auto& edge=Map.ZoneConnections[i];
        if (edge.Type!=0 && !edge.IsPassable) continue;
        add(edge.From,edge.To,edge.IsPassable);
    }
    for (const auto& span:lowSpans) add(span.from,span.to,false);
    std::set<int> reached{source};std::vector<int> pending{source};
    for (size_t n=0;n<pending.size();++n) {
        const auto it=edges.find(pending[n]);if (it==edges.end()) continue;
        for (const int next:it->second) {
            if (next==destination) return true;
            if (reached.insert(next).second) pending.push_back(next);
        }
    }
    return false;
}
bool Eligible(const FootClass& f) {
    const auto* type=f.Techno_Type_Class();
    if (!type || !assaultRoster.contains(type) || !Live(&f) || f.IsInLimbo || f.IsInTransport || f.Transporter ||
        f.Absorbed || f.IsALoaner || f.Airstrike || f.AIJob.id || f.Deactivated || f.IsUnderEMP() ||
        f.OperatorDeactivated || f.PowerDeactivated || f.MindControlledBy || type->ResourceGatherer ||
        type->DeploysInto || type->Speed<=0 || f.Cargo.How_Many()>0 ||
        (!f.Get_Primary_Weapon() && !f.Get_Secondary_Weapon())) return false;
    if ((f.Fetch_RTTI()==RTTI_AIRCRAFT || type->ConsideredAircraft) && type->MaxAmmo>0 && f.Ammo<=0) return false;
    return f.Fetch_RTTI()!=RTTI_INFANTRY || !static_cast<const InfantryClass&>(f).Class->IsEngineer;
}
namespace Routes=YR::ECS::AssaultRoutes;

Routes::Point PointOf(const TechnoClass& actor) {
    const auto at=actor.Get_Coord();
    return {at.X,at.Y};
}

bool ControlField(const HouseClass& owner,const TechnoClass* controller,Routes::Field& field) {
    if (!Live(controller) || controller->IsInLimbo || owner.Is_Ally(controller->House) ||
        !controller->IsDiscoveredByComputer) return false;
    const auto* data=controller->Get_Class_Weapon_Data(0);
    const auto* weapon=data ? data->Weapon : nullptr;
    if (!weapon || weapon->Range<=0) return false;
    field={PointOf(*controller),controller->Fetch_ID(),weapon->Range};
    return true;
}

struct Objectives {
    HouseClass& house;
    HouseClass& enemy;
    FootClass& unit;
    const std::map<int,TechnoClass*>& threats;
    int count,limit;

    BuildingClass* Candidate() const {
        const int index=Routes::Next(house.AIJobs.assault_cursor,count);
        auto* site=enemy.Buildings[index];
        return Live(site) && !site->IsInLimbo && site->IsDiscoveredByComputer &&
            TeamCombatOrders::CanAttack(unit,*site) ? site : nullptr;
    }
    void Score(Routes::Choice& best,int index,const BuildingClass& site) const {
        best.Consider(index,site.Class->IsConstructionYard,site.Class->ToBuild!=RTTI_NONE,unit.Distance(&site));
    }
    bool Unsafe(const BuildingClass& target) const {
        const Routes::Segment route(PointOf(unit),{PointOf(target),target.Fetch_ID()});
        for (const auto& [id,controller]:threats) {
            Routes::Field field;
            if (controller!=&target && ControlField(*unit.House,controller,field) && route.Crosses(field)) return true;
        }
        return false;
    }
    BuildingClass* Direct(bool avoid) const {
        Routes::Choice best;
        BuildingClass* target=nullptr;
        for (int n=0;n<limit;++n) {
            auto* site=Candidate();
            if (!site || (avoid && Unsafe(*site))) continue;
            Score(best,n,*site);
            if (best.index==n) target=site;
        }
        return target;
    }
    BuildingClass* Planned() const {
        Routes::Batch batch;
        BuildingClass* candidates[Routes::Batch::MaxGoals];
        const auto* allegiance=unit.House;
        const YR::ECS::CallbackRegistration source(unit,TargetTracker);
        // Native attack rules, including passengers and extension weapons,
        // run in roster order. Battle::Dispatch holds ReadOnlyScope during
        // weapon selection. Workers never query a DLL or the live roster.
        for (int n=0;n<limit;++n) {
            auto* site=Candidate();
            if (!source.Current(TargetTracker) || !unit.IsActive || unit.House!=allegiance) return nullptr;
            if (!site) continue;
            candidates[batch.sites]=site;
            batch.goals[batch.sites++]={PointOf(*site),site->Fetch_ID()};
        }
        if (!batch.sites) return nullptr;
        const bool direct=batch.sites==1 || threats.size()>Routes::Batch::MaxFields;
        if (!direct) {
            batch.origin=PointOf(unit);
            // Reuse the existing controller-only index. No map or techno scan.
            for (const auto& [id,controller]:threats)
                if (ControlField(*unit.House,controller,batch.fields[batch.threats])) ++batch.threats;
            batch.Evaluate(&YR::ECS::assaultWork);
        }
        Routes::Choice best;
        // The join precedes all reads of blocked[]. Distance still uses
        // native building footprints. The first equal-ranked candidate wins.
        for (unsigned i=0;i<batch.sites;++i) {
            auto* site=candidates[i];
            if (!source.Current(TargetTracker,site,batch.goals[i].id) ||
                (direct ? Unsafe(*site) : batch.Blocked(i))) continue;
            Score(best,int(i),*site);
        }
        return best.index<0 ? nullptr : candidates[best.index];
    }
};
TechnoClass* Objective(HouseClass& h,FootClass& unit) {
    auto* enemy=unsigned(h.Enemy)<unsigned(Houses.Count()) ? Houses[h.Enemy]:nullptr;
    if (!enemy || enemy->IsDefeated || h.Is_Ally(enemy) || !enemy->Buildings.Count()) return nullptr;
    return ChooseObjective(h,*enemy,unit,controllers,config.assault_budget,config.avoid && observing,
        YR::ECS::SimulationConfigured());
}
static bool Assault(FootClass& unit) {
    if (!config.assault_period || !Eligible(unit) || !Active(unit.House)) return false;
    auto& h=*unit.House;
    const int epoch=Service()->assault_wave(&config,Frame,h.HeapID,Feet.Count(),unit.AIJob.assault_epoch);
    if (epoch<0) return false;
    auto* target=Objective(h,unit);if (!target) return false;
    unit.AIJob.assault_epoch=epoch;
    if (config.forward_bases && h.ConYards.Count()>1) {
        auto* yard=h.ConYards[h.ConYards.Count()-1];
        if (Live(yard) && unit.Distance(yard)>14*CELL_LEPTON_W && yard->Distance(target)<unit.Distance(target)) {
            const Cell at=yard->Get_Cell()-Cell(2,2);
            if (Map.Is_Valid(at) && Map[at].Is_Clear_To_Move(unit.TClass->Speed,true,true,-1,unit.TClass->MZone) &&
                Claim(unit,4,*target,Map[at].Center_Coord())) {
                unit.Assign_Destination(&Map[at]);unit.QueueMission(MISSION_MOVE,false);return true;
            }
        }
    }
    if (Claim(unit,4,*target,unit.Get_Coord())) {
        unit.Assign_Target(target);unit.QueueMission(MISSION_ATTACK,false);Release(unit,14,false);return true;
    }
    return false;
}
#include "ai_deploy_runtime.inc"
}
BuildingClass* ChooseObjective(HouseClass& house,HouseClass& enemy,FootClass& unit,
    const std::map<int,TechnoClass*>& threats,int budget,bool avoid,bool planned) {
    const int count=enemy.Buildings.Count();
    const int limit=(std::min)(count,budget);
    if (limit<=0 || !unit.House) return nullptr;
    const auto* type=unit.TClass;
    if (!type) return nullptr;
    const bool check=avoid && !threats.empty() && !type->ImmuneToPsionics && !type->ImmuneToPsionicWeapons;
    const Objectives query{house,enemy,unit,threats,count,limit};
    if (check && planned && Routes::Batch::Fits(limit,threats.size())) return query.Planned();
    return query.Direct(check);
}
bool MapActive() {return config.mode==2 && config.map_adapt && Service();}
int MapWeight(HouseClass& h,int roles,int native) {
    if (!MapActive() || !roles || !Active(&h) || unsigned(h.HeapID)>=32) return native;
    Index();ScanMap();auto& state=mapContext[h.HeapID];
    if (state.frame!=Frame) {
        state={Frame,terrainCursor>=Map.Array.Length(),false};
        if (state.known && waterCells>landCells) {
            const int own=NearZone(h.Get_Base_Center());
            if (own>0) for (int i=0;i<Houses.Count();++i) {
                const auto* enemy=Houses[i];if (!enemy || enemy==&h || enemy->IsDefeated || h.Is_Ally(enemy) || enemy->Class->IsMultiplayPassive) continue;
                const int other=NearZone(enemy->Get_Base_Center());
                if (other>0 && other!=own && !PotentialRoute(own,other)) {state.island=true;break;}
            }
        }
    }
    return Service()->map_weight(&config,native,roles,state.known,state.island);
}
#include "ai_support_runtime.inc"
bool TeamTick(TeamClass& team) {
    if (config.mode && Service()) {Index();FrameBudget();}
    if (team.AISupport.active) return ReviewTeamSupport(team);
    if (!Active(team.House) || !team.Class || !team.Script || team.Suspended || team.IsReforming || team.IsLeaveMap) return false;
    auto* leader=TeamCombatOrders::Leader(team,true);if (!leader) return false;
    auto* focus=dynamic_cast<TechnoClass*>(team.MissionTarget);
    if (config.rescue && focus && focus->MindControlledBy && team.House->Is_Ally(focus->GetOriginalOwner())) {
        auto* controller=focus->MindControlledBy;
        if (Live(controller) && !team.House->Is_Ally(controller->House) && TeamCombatOrders::CanAttack(*leader,*controller)) {
            TeamCombatOrders::Stop(team,focus);team.Assign_Mission_Target(controller);TeamCombatOrders::Attack(team,*controller);
        }
        return false;
    }
    if (OfferTeamSupport(team,*leader)) return true;
    if (!config.assault_period || team.AssaultEpoch==Frame/(std::max)(600,config.assault_period)) return false;
    const auto mission=team.Script->Get_Current_Mission();const int action=int(mission.Mission);
    if (!team.Class->IsBaseDefense && action!=0 && !(action>=10000 && action<=10017)) return false;
    const int epoch=Service()->assault_wave(&config,Frame,team.House->HeapID,Feet.Count(),team.AssaultEpoch);
    if (epoch<0) return false;
    // Every member must participate: shared orders cannot strand carriers or harvesters.
    for (auto* f=team.Get_Member();f;f=f->Member) if (!Eligible(*f)) return false;
    auto* target=focus && Live(focus) && !team.House->Is_Ally(focus->House) ? focus:Objective(*team.House,*leader);
    if (!target) return false;team.AssaultEpoch=epoch;
    team.Assign_Mission_Target(target);TeamCombatOrders::Attack(team,*target);return false;
}
}

namespace GameExtensions::AIField {
namespace {
void RemoveWave(HouseClass& h,uint64_t wave) {
    if (!wave) return;
    // Only cancellation/completion: remove the exact synthetic plan node,
    // never a type sibling or a negative marker.
    for (int i=0;i<h.Base.Nodes.Count();++i) if (h.Base.Nodes[i].TemporaryWave==wave) {
        h.Base.Nodes.Delete_Index(i);return;
    }
}
static void Reactive(HouseClass& h) {
    if (config.mode!=2 || !config.reactive || !Active(&h)) return;
    RefreshDefenseCoverage(h);
    auto& s=h.AIJobs;bool underAttack=false;auto* attacker=ReactiveThreat(h,underAttack);
    const bool threat=attacker!=nullptr;
    if (threat) h.AIReactive.last_threat=Frame;
    if (s.temp_product>0) {
        auto* f=h.Primary_ForDefenses;auto* product=f ? f->Get_Object():nullptr;
        if (!product || product->Fetch_ID()!=s.temp_product || !product->TClass || product->TClass->Fetch_Heap_ID()!=s.temp_type) {
            RemoveWave(h,s.temp_wave);s.temp_product=0;return;
        }
        if ((!threat && Frame-h.AIReactive.last_threat>=config.defense_quiet) ||
            (f->Has_Completed() && s.temp_ready && Frame-s.temp_ready>600)) {
            h.Abandon_Production(RTTI_BUILDINGTYPE,s.temp_type,product->TClass->Naval,true);
            RemoveWave(h,s.temp_wave);s.temp_product=0;s.temp_next=Frame+config.defense_quiet;return;
        }
        f->Set_Local_Power(RuleViews::AIMargin(h)>=0);
        if (f->Has_Completed() && !s.temp_ready) s.temp_ready=Frame;
        return;
    }
    if (!threat) {if (Frame-h.AIReactive.last_threat>config.defense_quiet) {s.temp_wave=0;s.temp_spacing_used=0;}return;}
    if (s.temp_wave || Frame<s.temp_next || h.Primary_ForDefenses || !h.ConYards.Count()) return;
    Coord protect;if (!PredictedNearBase(h,*attacker,&protect)) return;
    BuildingTypeClass* best=nullptr;int cost=INT_MAX;
    const auto& list=h.Base_Defenses();
    // Existing side defense catalog only, once per incident. No world scan.
    for (int i=0;i<list.Count();++i) {
        auto* t=const_cast<BuildingTypeClass*>(list[i]);if (!t || t->BuildCat!=5 || t->IsWall || t->Naval || t->Level>h.Control.TechLevel ||
            h.Can_Build(t,false,false)<=0 || t->Cost_Of(&h)>=cost) continue;
        const auto* data=t->GetWeapon(0);const auto* w=data ? data->Weapon:nullptr;
        if (!w || !w->Bullet || !w->WarheadPtr || (attacker->In_Air() ? !w->Bullet->IsAntiAircraft:!w->Bullet->IsAntiGround) ||
            w->WarheadPtr->Versus(attacker->TClass->Armor)<=0.) continue;
        best=t;cost=(std::max)(0,t->Cost_Of(&h));
    }
    if (!best || h.Available_Money()<cost || (!underAttack && h.Available_Money()-cost<config.defense_reserve) ||
        !Budget(h,5,cost,0,false,attacker->In_Air(),best->HeapID)) return;
    // The preparation anchor is not a placement promise. The paid tower
    // remains in limbo until DefensePlacement validates real enemy coverage.
    const Cell cell=protect.As_Cell();
    if (cell==CELL_NONE || !Map.Is_Valid(cell) || h.AIJobs.next==UINT64_MAX) {Receipt(h,5,false);return;}
    s.temp_wave=++s.next;s.temp_type=best->HeapID;s.temp_ready=0;
    BaseNodeClass node(best->HeapID,cell);node.TemporaryWave=s.temp_wave;
    if (!h.Base.Nodes.Add(node)) {Receipt(h,5,false);s.temp_wave=0;return;}
    const int ordinal=h.Base.Nodes.Count()-1;
    ProductionAdmission::TryDefense(h,best->HeapID,ordinal);
    if (auto* f=h.Primary_ForDefenses; f && f->Get_Object() && f->Get_Object()->TClass==best &&
        ordinal<h.Base.Nodes.Count() && h.Base.Nodes[ordinal].DefenseOrder==f->Fetch_ID()) s.temp_product=f->Get_Object()->Fetch_ID();
    else {RemoveWave(h,s.temp_wave);s.temp_wave=0;s.temp_next=Frame+150;}
    Receipt(h,5,s.temp_wave!=0);
}
}
bool AllowedSite(const HouseClass& h,const BuildingTypeClass& type,const Cell& at) {
    if (!Active(&h) || !observing) return true;
    PrepareDefenseIdentities();const auto policy=spacing.find(type.HeapID);
    if (policy==spacing.end()) return true;
    Index();const double gap=policy->second;
    const auto family=defenseFamilies.find(type.HeapID);
    const auto same=[&](int id) {return id==type.HeapID || (family!=defenseFamilies.end() &&
        std::binary_search(family->second.begin(),family->second.end(),id));};
    const auto close=[&](int x,int y,int width,int height) {
        const double dx=(std::max)({0.,double(x)-at.X-type.Width(),double(at.X)-x-width});
        const double dy=(std::max)({0.,double(y)-at.Y-type.Height(false),double(at.Y)-y-height});
        return dx*dx+dy*dy<gap*gap;
    };
    bool collision=false;
    const auto inspect=[&](int id) {
        const auto found=sameType.find({h.Fetch_ID(),id});if (found==sameType.end()) return false;
        for (const auto& [key,b]:found->second) {
            if (!Live(b) || b->IsInLimbo || b->House!=&h || b->PositionCell==at || b->CurrentMission==MISSION_DECONSTRUCTION) continue;
            if (close(b->PositionCell.X,b->PositionCell.Y,b->Class->Width(),b->Class->Height(false))) return true;
        }
        return false;
    };
    if (family!=defenseFamilies.end()) {
        for (const int id:family->second) if (inspect(id)) {collision=true;break;}
    } else collision=inspect(type.HeapID);
    if (!collision) for (int i=0;i<h.Base.Nodes.Count();++i) {
        const auto& n=h.Base.Nodes[i];
        if (!same(n.Type) || !n.DefenseOrder || n.Placed || n.CellID==at || n.CellID==CELL_NONE ||
            unsigned(n.Type)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[n.Type]) continue;
        const auto* form=BuildingTypes[n.Type];
        if (close(n.CellID.X,n.CellID.Y,form->Width(),form->Height(false))) {collision=true;break;}
    }
    if (!collision) return true;
    return config.reactive && h.AIJobs.temp_wave && same(h.AIJobs.temp_type) &&
        !h.AIJobs.temp_spacing_used && h.AIReactive.under_attack_until>=Frame && h.AIReactive.under_attack_until>0;
}

void Placed(BuildingClass& b,uint64_t wave) {
    if (!b.House || !wave || b.House->AIJobs.temp_wave!=wave || (b.Class->HeapID!=b.House->AIJobs.temp_type &&
        (unsigned(b.House->AIJobs.temp_type)>=unsigned(BuildingTypes.Count()) ||
            !RuleViews::CountsAs(BuildingTypes[b.House->AIJobs.temp_type],b.Class)))) return;
    b.AITemporaryWave=wave;b.AITemporaryOwner=b.House->Fetch_ID();b.AITemporaryThreat=Frame;b.AITemporarySale=0;
    b.House->AIJobs.temp_spacing_used=1;b.House->AIJobs.temp_product=0;
}
void BuildingTick(BuildingClass& b) {
    if (!b.AITemporaryWave || !b.House) return;
    if (b.House->Fetch_ID()!=b.AITemporaryOwner) {b.AITemporaryWave=0;return;}
    if (!Active(b.House) || b.IsInLimbo || !b.ActuallyPlacedOnMap || !config.reactive) return;
    bool attacked=false;auto* threat=ReactiveThreat(*b.House,attacked);
    if (threat && PredictedNearBase(*b.House,*threat) &&
        b.Distance(threat)<=int(config.defense_lookahead*CELL_LEPTON_W)) b.AITemporaryThreat=Frame;
    if (!b.AITemporarySale && Frame-b.AITemporaryThreat>=config.defense_quiet &&
        b.CurrentMission!=MISSION_CONSTRUCTION && b.CurrentMission!=MISSION_DECONSTRUCTION && b.MissionQueue!=MISSION_DECONSTRUCTION) {
        b.AITemporarySale=1;b.Sell_Back(1);
    }
}
int RefineryScore(const HouseClass& h,const BuildingTypeClass& type,const Cell& cell,int native) {
    if (config.mode!=2 || !config.support || !Active(&h) || !type.ResourceDestination) return native;
    Index();
    // Sixty-four deterministic local probes forecast 600 frames of growth.
    // Live ore levels reflect depletion; unreachable ground is excluded.
    // Existing refineries are fetched from at most nine local 16-cell bins.
    Cell competitors[32];int count=0;
    const int bx=int(cell.X)/16,by=int(cell.Y)/16;
    for (int y=(std::max)(0,by-1);y<=(std::min)(24,by+1);++y)
        for (int x=(std::max)(0,bx-1);x<=(std::min)(24,bx+1);++x) {
            const auto group=refineryBins.find({h.Fetch_ID(),x+y*32});if(group==refineryBins.end())continue;
            for (const auto& [id,b]:group->second) if (Live(b) && !b->IsInLimbo) {
                if (count==32) return native;competitors[count++]=b->Get_Cell();
            }
        }
    const int zone=Map.Get_Cell_Zone(&cell,MZONE_NORMAL,false);int64_t benefit=0;
    for (int y=-14;y<=14;y+=4) for (int x=-14;x<=14;x+=4) {
        const Cell at=cell+Cell(x,y);
        if (!Map.Is_Valid(at) || !Map.In_Radar(at) || (zone>0 && Map.Get_Cell_Zone(&at,MZONE_NORMAL,false)!=zone)) continue;
        const auto& tile=Map[at];const int kind=int(tile.Tiberium_Type_Here());
        if (unsigned(kind)>=unsigned(Tiberiums.Count()) || !Tiberiums[kind]) continue;
        const auto* ore=Tiberiums[kind];int64_t forecast=(std::max)(0,tile.Tiberium_Value());
        if (tile.Can_Tiberium_Grow() && std::isfinite(ore->GrowthPercentage)) {
            const int capacity=(std::max)(0,ore->FrameCount-1-int(tile.OverlayData));
            const double expected=600.*(std::clamp)(ore->GrowthPercentage,0.,1.)/(std::max)(1,ore->GrowthDelay);
            const double growth=(std::min)(double(capacity),expected);
            forecast+=int64_t(growth*(std::max)(0,ore->CreditValue));
        }
        const int distance=std::abs(x)+std::abs(y)+2;
        int serviced=0;
        for (int i=0;i<count;++i) {
            const int existing=std::abs(int(at.X)-competitors[i].X)+std::abs(int(at.Y)-competitors[i].Y)+2;
            if (existing<=distance) ++serviced;
        }
        // Current fleet demand discounts fields already served by closer docks.
        const int demand=(std::max)(1,h.CountResourceGatherers)/(std::max)(1,h.CountResourceDestinations);
        benefit+=forecast*32/(distance*(1+serviced*(1+demand)));
    }
    return int((std::clamp)(int64_t(native)-benefit*16,int64_t(INT_MIN),int64_t(INT_MAX)));
}
}

namespace GameExtensions::AIField {
uint64_t Digest() {
    uint64_t hash=14695981039346656037ull;const auto word=[&](uint64_t v){hash=(hash^v)*1099511628211ull;};
#define AI_WORD(field) word(config.field)
    AI_WORD(mode);AI_WORD(diagnostics);AI_WORD(trace);AI_WORD(scan);AI_WORD(interval);AI_WORD(arbitrate);AI_WORD(submit);
    AI_WORD(reserve);AI_WORD(candidates);AI_WORD(factories);AI_WORD(probe);AI_WORD(age_step);AI_WORD(age_limit);AI_WORD(support);
    AI_WORD(combat_deploy);AI_WORD(radius);AI_WORD(naval_radius);AI_WORD(chase);AI_WORD(naval_chase);AI_WORD(quiet);
    AI_WORD(duration);AI_WORD(responders);AI_WORD(garrison);AI_WORD(max_unready);AI_WORD(reactive);AI_WORD(defense_quiet);
    AI_WORD(defense_reserve);AI_WORD(assault_period);AI_WORD(assault_budget);AI_WORD(forward_bases);AI_WORD(rescue);AI_WORD(avoid);AI_WORD(map_adapt);
#undef AI_WORD
    word(config.defense_predict);word(std::bit_cast<uint64_t>(config.defense_lookahead));
    word(std::bit_cast<uint64_t>(config.naval_weight));word(std::bit_cast<uint64_t>(config.air_weight));
    for (const auto& [key,list]:plans) {word(key.first);word(key.second);for (const auto& p:list) {
        word(p.count);word(p.total);word(p.roles);word(p.priority);word(p.allowed);
        for (int i=0;i<p.count;++i) {word(p.entries[i].type);word(p.entries[i].count);}
    }}
    for (const auto& [type,gap]:spacing) {word(type);word(std::bit_cast<uint64_t>(gap));}
    for (const auto type:deployTypes) word(type);
    return hash;
}
}

namespace GameExtensions::AIField {
bool AllowBuilding(const HouseClass& h,const BuildingTypeClass& type) {
    if (config.mode!=2 || !config.garrison || !Active(&h) || !h.Class) return true;
    const auto proposed=plans.find({type.HeapID,h.Class->HeapID});if (proposed==plans.end()) return true;
    bool obtainable=false;
    for (const auto& plan:proposed->second) {
        if (!plan.allowed) continue;bool ready=true;
        for (int i=0;i<plan.count;++i) {
            const int index=plan.entries[i].type;
            const auto* unit=type.Bunker ? static_cast<TechnoTypeClass*>(UnitTypes[index]):static_cast<TechnoTypeClass*>(InfantryTypes[index]);
            if (!unit || (YR::Common::Active(h,YR::Common::TypeKey::From(*unit))<plan.entries[i].count &&
                h.Can_Build(unit,false,false)<=0)) {ready=false;break;}
        }
        if (ready) {obtainable=true;break;}
    }
    if (!obtainable) return false;
    int unfinished=0;
    const auto count=[&](const auto& roster) {
        for (int i=0;i<roster.Count();++i) {
            const auto* b=roster[i];if (!b || !Site(*b,h)) continue;
            const auto* p=Plan(*b);if (p && Occupants(*b)<p->total) ++unfinished;
        }
    };
    count(h.Occupiables);count(h.Bunkers);
    FactoryClass* pending[]={h.BuildingFactory,h.Primary_ForDefenses};
    for (const auto* f:pending) if (f) {
        const auto* product=f->Get_Object();
        if (product && product->Fetch_RTTI()==RTTI_BUILDING && product->TClass && product->IsInLimbo &&
            plans.contains({product->TClass->Fetch_Heap_ID(),h.Class->HeapID})) ++unfinished;
    }
    return unfinished<config.max_unready;
}
}

#include "ai_defense_prediction.inc"

#include "ai_frontline.inc"
