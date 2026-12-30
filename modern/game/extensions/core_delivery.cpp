// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "core_delivery.h"
#include "rule_views.h"
#include "yrpp_b2_followup_access.h"
#include "placement_forms.h"
#include "core_flight.h"
#include "phase3_rules.h"
#include "site_values.h"
#include "upgrade_work.h"
#include "ccrand.h"
#include <charconv>
#include <bit>
#include <cmath>
#include <string_view>
#include <vector>
#include <tuple>
#include "core_policy.h"
#include "attach_runtime.h"
#include "observation_runtime.h"
#include "game/common_object.h"
#include "unit_runtime.h"
#include "unit_spawn.h"
#include "line_job.h"
#include "production_lines.h"
#include "rules_session.h"
#include "service_lookup.h"
#include "optional_policies.h"
#include "../production_index.h"
#include "counter_runtime.h"
#include "globals.h"
#include "index.h"
#include "target.h"
#include "_rules.h"
#include "rules.h"
#include "building.h"
#include "builtype.h"
#include "factory.h"
#include "house.h"
#include "houstype.h"
#include "ilocos.h"
#include "unittype.h"
#include "unit.h"
#include "aircraft.h"
#include "airctype.h"
#include "cell.h"
#include "mouse.h"
#include "voc.h"
#include "vox.h"
#include "session.h"
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

namespace GameExtensions::Core {
namespace {
const YR_CorePolicyV1* service() {
    if (!RulesActive()) return nullptr;
    const auto* p=Lookup<YR_CorePolicyV1>(YR_CORE_POLICY_SERVICE,1);
    if (!p) {
        constexpr auto bytes=offsetof(YR_CorePolicyV1,routed_plan);
        static uint64_t epoch=0;
        static YR_CorePolicyV1 legacy{};
        auto& module=GameModule();
        if (module.ServiceRevision()!=epoch) {
            epoch=module.ServiceRevision();
            legacy={};
            auto* old=static_cast<const YR_CorePolicyV1*>(module.FindService(YR_CORE_POLICY_SERVICE,1,bytes));
            if (old && old->struct_size>=bytes) std::memcpy(&legacy,old,bytes);
        }
        p=&legacy;
    }
    return p && p->plan && p->stage && p->due && p->descend ? p : nullptr;
}
TechnoTypeClass* carrier(const YR_CorePlanV1&);
bool plan(HouseClass& h,const TechnoTypeClass& t,YR_CorePlanV1& out,YR_CoreRouteV1* route=nullptr,YR_CoreTimingV1* timing=nullptr,int32_t* source=nullptr,YR_CoreOptionsV1* options=nullptr,int32_t* buildFirst=nullptr) {
    if (t.Fetch_RTTI()!=RTTI_BUILDINGTYPE || !h.Class) return false;
    auto& b=static_cast<const BuildingTypeClass&>(t);
    const auto* p=service();
    YR_CoreRouteV1 scratch{};
    if (!p || b.IsWall || b.IsFirestormWall || b.ToOverlay || b.PowersUpBuilding[0] ||
        Units::Universal(b.Name())) return false;
    YR_CoreTimingV1 stage{0,1};
    const auto* ext=Policies::Tail<YR_CoreTimedPolicyV1>(YR_CORE_POLICY_SERVICE);
    const auto* extra=Policies::Tail<YR_CoreSourcePolicyV1>(YR_CORE_POLICY_SERVICE);
    const auto* advanced=Policies::Tail<YR_CoreOptionsPolicyV1>(YR_CORE_POLICY_SERVICE);
    const auto* placement=Policies::Tail<YR_CorePlacementPolicyV1>(YR_CORE_POLICY_SERVICE);
    const bool positioned=placement && placement->placement_plan;
    int32_t first=1;
    YR_CoreOptionsV1 behavior{};
    const bool extended=advanced && advanced->options_plan;
    const bool detailed=extra && extra->source_plan;
    const bool timed=positioned || extended || detailed || (ext && ext->timed_plan);
    int32_t origin=b.HeapID;
    const int side=int(h.Class->Side);
    if (!(positioned ? placement->placement_plan(side,b.HeapID,&out,route ? route : &scratch,&stage,&origin,&behavior,&first) :
        extended ? advanced->options_plan(side,b.HeapID,&out,route ? route : &scratch,&stage,&origin,&behavior) :
        detailed ? extra->source_plan(side,b.HeapID,&out,route ? route : &scratch,&stage,&origin) :
        timed ? ext->timed_plan(side,b.HeapID,&out,route ? route : &scratch,&stage) :
        p->routed_plan ? p->routed_plan(side,b.HeapID,&out,route ? route : &scratch) :
        p->plan(side,b.HeapID,&out))) return false;
    if (unsigned(origin)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[origin]) return false;
    if (source) *source=origin;
    if (timing) *timing=stage;
    if (options) *options=behavior;
    if (buildFirst) *buildFirst=first;
    if (behavior.paradrop) {
        if (!*behavior.transport || behavior.transport[sizeof behavior.transport-1]) return false;
        auto transportPlan=out;
        std::memcpy(transportPlan.vehicle,behavior.transport,sizeof transportPlan.vehicle);
        auto* plane=carrier(transportPlan);
        auto* cargo=carrier(out);
        if (!plane || plane->Fetch_RTTI()!=RTTI_AIRCRAFTTYPE || plane->MaxPassengers<1 ||
            !cargo || cargo->Fetch_RTTI()!=RTTI_UNITTYPE ||
            (plane->SizeLimit>0 && cargo->Size>plane->SizeLimit)) return false;
    }
    // Only airborne carriers can enter from the map edge.
    if (!behavior.paradrop && (route ? route : &scratch)->edge && *out.vehicle && !out.vehicle[sizeof(out.vehicle)-1]) {
        auto* u=carrier(out);
        if (!u || (u->Fetch_RTTI()!=RTTI_AIRCRAFTTYPE && !IsEqualCLSID(u->Locomotor,CLSID_JumpjetLocomotion))) return false;
    }
    return (out.build_frames>0 || (timed && out.build_frames==-1)) && out.deploy_frames>=-1 &&
        *out.vehicle && !out.vehicle[sizeof(out.vehicle)-1];
}
int CoreFrames(const HouseClass& owner,const BuildingTypeClass& type,int frames,bool bonus) {
    if (frames<0) return (std::max)(1,type.Build_Time_For(owner,bonus));
    if (!frames || !bonus || !Rule) return frames;
    const double factor=Rule->MultipleFactory;
    if (!std::isfinite(factor) || factor<=0. || factor==1.) return frames;
    // Fixed durations receive only MultipleFactory. Truncate per extra yard
    // as in the native clock. Read the indexed count once at stage start.
    int n=Counters::SpeedFactories(owner,RTTI_BUILDINGTYPE,false);
    for (;n>1;--n) {
        const double scaled=frames*factor;
        const int next=scaled>=INT_MAX ? INT_MAX : (std::max)(1,int(scaled));
        if (next==frames) break;
        frames=next;
    }
    return frames;
}
// From_Name scans the type registries. Resolve once per configured
// carrier (including unknown names), never once per sidebar refresh.
std::map<std::string,std::pair<int,bool>,std::less<>> carriers;
struct LaunchEffect { std::string name; bool phobos; };
std::unordered_map<const BuildingTypeClass*,std::vector<LaunchEffect>> effects;
std::uint64_t rules=1;
TechnoTypeClass* carrier(const YR_CorePlanV1& p) {
    auto it=carriers.find(p.vehicle);
    if (it==carriers.end()) {
        const int unit=int(UnitTypeClass::From_Name(p.vehicle));
        it=carriers.emplace(p.vehicle,std::pair{unit>=0 ? unit : int(AircraftTypeClass::From_Name(p.vehicle)),unit<0}).first;
    }
    const auto [id,air]=it->second;
    TechnoTypeClass* t=nullptr;
    if (air) {
        if (unsigned(id)<unsigned(AircraftTypes.Count())) t=AircraftTypes[id];
    } else if (unsigned(id)<unsigned(UnitTypes.Count())) t=UnitTypes[id];
    if (!t || t->DeploysInto) return nullptr;
    if (air) return t;
    const auto& loco=t->Locomotor;
    return IsEqualCLSID(loco,CLSID_JumpjetLocomotion) || IsEqualCLSID(loco,CLSID_DriveLocomotion) ||
        IsEqualCLSID(loco,CLSID_WalkLocomotion) || IsEqualCLSID(loco,CLSID_MechLocomotion) ||
        IsEqualCLSID(loco,CLSID_HoverLocomotion) ? t : nullptr;
}
bool valid(Cell pos) {
    return unsigned(pos.X)<MAP_CELL_W && unsigned(pos.Y)<MAP_CELL_H &&
        Map.Is_Valid(pos) && Map.In_Local_Radar(pos,false) && Map[pos].CellID==pos;
}
Cell destination(BuildingClass& b,Cell target) {
    const auto* form=Placing::Selected(b);
    const auto* api=Policies::Tail<YR_CoreDispatchV1>(YR_CORE_POLICY_SERVICE);
    const bool inset=api && api->inset ? api->inset(form->Width(),form->Height(false))!=0 :
        form->Width()>2 || form->Height(false)>2;
    return inset ? target+Cell(1,1) : target;
}
struct Trip {
    FactoryClass* order{};
    FootClass* unit{};
    bool counted{};
    int type{-1};
    // A new target or a reload grants AI carriers fresh progress grace.
    int lastProgress{-1}, bestDistance{}, cursor{};
    std::int64_t nextSearch{};
    Coord previousFlight{};
    bool seenFlight{};
    bool held{};
    std::tuple<const HouseClass*,int,int,bool> lane{};
};
using Lane=decltype(Trip::lane);
std::map<Lane,int> holds;
Lane lane(const HouseClass& h,const BuildingTypeClass& t,const TechnoClass* producer) {
    const bool local=producer && (!h.Is_Human_Player() || Lines::Independent(*producer));
    return {&h,local ? producer->Fetch_ID() : -1,local ? 0 : int(t.BuildCat==5),t.Naval};
}
void unhold(Trip& trip) {
    if (!trip.held) return;
    auto it=holds.find(trip.lane);
    if (it!=holds.end() && !--it->second) holds.erase(it);
    trip.held=false;
}
struct Dispatch {
    bool restoreHolds{};
    std::map<int,Trip> orders;
    std::set<int> pending;
    std::map<int,int> nodes;
    int count{};
};
struct Notice {
    const HouseClass* owner{};
    int frame{},limit{};
} notice;
// The owning factory is native and saved. These are disposable reverse links.
// Tick only the requesting house's dispatched orders in stable factory ID order.
std::unordered_map<const HouseClass*,Dispatch> active;
std::unordered_map<int,Trip*> flights;
// Aircraft enter idle mode inside Unlimbo, before the paid order can
// commit. Limit this exemption to that specific map-edge insertion.
thread_local const TechnoClass* entering{};
struct EdgeEntry {
    const TechnoClass* prior=entering;
    explicit EdgeEntry(const TechnoClass* u) { entering=u; }
    ~EdgeEntry() { entering=prior; }
};
// Several released orders can deploy for a single producer. Keep maxima
// at the source, so drawing never searches orders or consults the exit.
struct Gauge {
    FactoryClass* order{};
    int lane{},value{};
};
struct ProducerBars {
    const HouseClass* owner{};
    std::map<int,Gauge> orders;
    std::multiset<int> values[2];
};
std::unordered_map<int,ProducerBars> producers;
constexpr int fabrication=-3, travel=-4, deployment=-5, manual=-6, deployHere=-7, restoreUnit=-8;
constexpr int aiFabrication=-9, aiReady=-10, waitingExit=-11;
// Map coordinates use fewer than 14 bits. Keep the node ownership tag
// with the destination, including during an interrupted insertion.
static_assert(MAP_CELL_H<16384);
constexpr int nodeTag=1<<30;
int packed(Cell at) { return int(at.X)|(int(at.Y)<<16); }
void refresh(const HouseClass* owner) {
    if (owner && owner==PlayerPtr && GameActive && !ScenarioInit) Map.FUN_006A5ED0();
}
}

struct Job {
    // Tagged uses of the saved producer clock. The primary factory keeps
    // interval=0. After release an unqueued, zero-balance factory owns the
    // product. Its nonzero interval excludes ordinary production AI.
    static bool ai(const FactoryClass& f) { return f.LineProbe==aiFabrication || f.LineProbe==aiReady; }
    static bool waiting(const FactoryClass& f) { return f.LineProbe==waitingExit; }
    static bool making(const FactoryClass& f) { return f.LineProbe==fabrication || ai(f) || waiting(f); }
    static OrderState inspect(const FactoryClass& f) {
        return {f.CorePlacement,f.CoreTarget,f.LineElapsed,f.Balance};
    }
    static bool needsPlacement(const FactoryClass& f) { return making(f) && f.CorePlacement==1; }
    static bool consumeRetry(FactoryClass& f) {
        if (f.CorePlacement!=2 && !retryDue(f)) return false;
        f.CorePlacement=0;
        return true;
    }
    static bool flying(const FactoryClass& f) {
        return f.LineProbe==travel || f.LineProbe==manual || f.LineProbe==deployHere || f.LineProbe==restoreUnit;
    }
    static bool dispatched(const FactoryClass& f) { return flying(f) || f.LineProbe==deployment; }
    static int progress(const FactoryClass& f) {
        const int step=f.Production.Fetch_Stage();
        return (making(f) || f.LineProbe==deployment) &&
            step>=0 && step<=FactoryClass::STEP_COUNT ? step : -1;
    }
    static void track(FactoryClass& f,int id) {
        auto* obj=f.Get_Object();
        if (id<0 || !f.House || !obj || obj->Fetch_RTTI()!=RTTI_BUILDING ||
            (!making(f) && !dispatched(f)) || !static_cast<BuildingClass*>(obj)->Class) return;
        if (f.CoreProducerID!=id) untrack(f);
        f.CoreProducerID=id;
        auto& bars=producers[id];
        bars.owner=f.House;
        const int lane=static_cast<BuildingClass*>(obj)->Class->BuildCat==5;
        const int value=progress(f);
        if (bars.orders.try_emplace(f.Fetch_ID(),Gauge{&f,lane,value}).second)
            bars.values[lane].insert(value);
    }
    static void update(FactoryClass& f) {
        // Detached orders have no native sidebar link to report a changed stage.
        if (f.LineProbe==deployment && f.House==PlayerPtr && GameActive && !ScenarioInit) {
            if (auto* obj=f.Get_Object(); obj && obj->TClass)
                Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(RTTI_BUILDINGTYPE,
                    obj->TClass->Fetch_Heap_ID(),obj->TClass->Naval));
        }
        if (f.CoreProducerID<0) return;
        auto it=producers.find(f.CoreProducerID);
        if (it==producers.end()) return;
        auto& bars=it->second;
        auto entry=bars.orders.find(f.Fetch_ID());
        if (entry==bars.orders.end()) return;
        auto& gauge=entry->second;
        const int value=progress(f);
        if (value==gauge.value) return;
        auto& values=bars.values[gauge.lane];
        // The node already exists. No allocation on stage changes.
        auto node=values.extract(gauge.value);
        if (node.empty()) return;
        node.value()=gauge.value=value;
        values.insert(std::move(node));
    }
    static void untrack(FactoryClass& f) {
        if (f.CoreProducerID<0) return;
        auto it=producers.find(f.CoreProducerID);
        f.CoreProducerID=-1;
        if (it==producers.end()) return;
        auto& bars=it->second;
        auto entry=bars.orders.find(f.Fetch_ID());
        if (entry==bars.orders.end() || entry->second.order!=&f) return;
        auto& values=bars.values[entry->second.lane];
        if (auto value=values.find(entry->second.value);value!=values.end()) values.erase(value);
        bars.orders.erase(entry);
        if (bars.orders.empty()) producers.erase(it);
    }
    static void lostProducer(const TechnoClass& b) {
        auto it=producers.find(b.Fetch_ID());
        if (it==producers.end()) return;
        // Only the jobs linked to a producer being captured or destroyed.
        // Retire saved IDs too, before a new owner can reuse this facility.
        for (const auto& [id,g]:it->second.orders) g.order->CoreProducerID=-1;
        producers.erase(it);
    }
    static bool bind(FactoryClass& f,bool independent,bool yard=false) {
        auto* obj=f.Get_Object();
        if (!obj || !f.House || obj->Fetch_RTTI()!=RTTI_BUILDING || !obj->IsInLimbo ||
            yard==f.House->Is_Human_Player()) return false;
        auto* t=static_cast<BuildingClass*>(obj)->Class;
        if (const auto* view=RuleViews::Type(t);view && view->limbo_build) return false;
        YR_CorePlanV1 cfg{};
        YR_CoreTimingV1 timing{};
        int32_t first=1;
        if (!t || (!yard && !independent && f.House->Fetch_Factory(RTTI_BUILDINGTYPE,t->Naval,t->BuildCat)!=&f) ||
            !plan(*f.House,*t,cfg,nullptr,&timing,nullptr,nullptr,&first) || !carrier(cfg)) return false;
        f.LineProbe=yard ? aiFabrication : fabrication;
        f.CorePlacement=first ? 0 : 1;
        f.CoreTarget=-1;
        // The independent producer owns LineFrame as its last update tick.
        // A positive LineInterval keeps global Factory::AI from billing it.
        const int frames=CoreFrames(*f.House,*t,cfg.build_frames,timing.build_bonus!=0);
        if (independent) f.LineInterval=frames;
        // For placement-first AI, this is the start of the yard placement
        // timeout until it accepts a target. No installments before that.
        else f.LineFrame=yard && !first ? Frame : frames;
        f.LineElapsed=0;
        if (yard) index(f);
        ProductionIndex::ClockChanged(f);
        refresh(f.House);
        return cfg.max_active>0;
    }
    static bool advance(FactoryClass& f) {
        if (!making(f)) return false;
        if (f.LineProbe==aiReady || waiting(f) || f.CorePlacement==1) return true;
        const auto* p=service();
        const int duration=f.LineInterval ? f.LineInterval : f.LineFrame;
        if (!p || !f.Object || !f.House || f.IsSuspended || f.LineElapsed<0 || f.LineElapsed>=duration) return true;
        const int now=p->stage(f.LineElapsed,duration);
        const int next=p->stage(f.LineElapsed+1,duration);
        const int cost=p->due(f.Balance,now,next);
        if (cost>0) {
            if (cost>f.House->Available_Money()) { f.OnHold=true; return true; }
            const int paid=f.House->Spend_Money(cost);
            if (paid>0) f.Balance-=paid;
            if (paid<cost) { f.OnHold=true; return true; }
        }
        f.OnHold=false;
        ++f.LineElapsed;
        f.Production.Set_Stage(next);
        if (next!=now) { f.IsDifferent=true; update(f); }
        if (next==FactoryClass::STEP_COUNT) {
            f.Suspend(false);
            if (f.CorePlacement==2 && !ai(f)) {
                auto& b=*static_cast<BuildingClass*>(f.Get_Object());
                postpone(f,b,Cell(short(f.CoreTarget&65535),short((f.CoreTarget>>16)&0x3fff)));
            }
            if (ai(f)) {
                f.LineProbe=aiReady;
                f.LineFrame=Frame;
            }
        }
        return true;
    }
    static void reserve(FactoryClass& f,Trip& trip) {
        YR_CorePlanV1 cfg{};
        YR_CoreOptionsV1 options{};
        if (plan(*f.House,*f.Get_Object()->Techno_Type_Class(),cfg,nullptr,nullptr,nullptr,&options) && options.wait) {
            auto* entry=TargetTracker.Find_Index(f.CoreProducerID);
            auto* producer=entry ? dynamic_cast<TechnoClass*>(entry->Data) : nullptr;
            if (producer && producer->House!=f.House) producer=nullptr;
            trip.lane=lane(*f.House,*static_cast<BuildingClass*>(f.Get_Object())->Class,producer);
            ++holds[trip.lane];
            trip.held=true;
        }
    }
    // The native index precedes extension activation on load. Reconstruct
    // derived lane holds at first admission, after providers and producer IDs
    // are bound. Only this house's live orders are visited, once per reload.
    static void bindHolds(const HouseClass& h) {
        auto it=active.find(&h);
        if (it==active.end() || !it->second.restoreHolds || !service()) return;
        it->second.restoreHolds=false;
        for (auto& [id,trip]:it->second.orders)
            if (trip.counted && !trip.held && dispatched(*trip.order) && trip.order->Get_Object())
                reserve(*trip.order,trip);
    }
    static void index(FactoryClass& f,FootClass* unit=nullptr) {
        if (f.CoreProducerID>=0) track(f,f.CoreProducerID);
        if ((!dispatched(f) && !ai(f) && !(waiting(f) && f.Get_Object()) && f.CorePlacement!=2) || !f.House) return;
        auto& state=active[f.House];
        auto& trip=state.orders[f.Fetch_ID()];
        // A paid order waiting at the door still occupies its original lane.
        const bool counted=(ai(f) || f.CorePlacement!=2) && !waiting(f) && f.Get_Object() && (f.LineProbe==deployment || f.LineFrame>=0);
        state.count+=int(counted)-int(trip.counted);
        unhold(trip);
        trip={&f,unit,counted};
        if (dispatched(f) && counted) {
            if (unit) reserve(f,trip);
            else state.restoreHolds=true;
        }
        // Restore only this saved carrier ID after swizzling; no aircraft scan.
        if (!unit && flying(f) && f.LineFrame>=0) {
            auto* entry=TargetTracker.Find_Index(f.LineFrame);
            auto* actor=entry ? dynamic_cast<FootClass*>(entry->Data) : nullptr;
            if (actor && actor->Fetch_ID()==f.LineFrame && actor->House==f.House) trip.unit=actor;
        }
        if (trip.unit) {
            trip.previousFlight=trip.unit->Get_Coord();
            trip.seenFlight=true;
        }
        if (counted && (ai(f) || (flying(f) && (f.LineElapsed&nodeTag)))) {
            trip.type=f.Get_Object()->Techno_Type_Class()->Fetch_Heap_ID();
            if (ai(f)) state.pending.insert(trip.type);
            else state.nodes[f.LineElapsed]=trip.type;
        }
        if (flying(f) && f.LineFrame>=0) flights[f.LineFrame]=&trip;
    }
    static void release(FactoryClass& f) {
        auto it=active.find(f.House);
        if (it==active.end()) return;
        auto pos=it->second.orders.find(f.Fetch_ID());
        if (pos==it->second.orders.end() || pos->second.order!=&f || !pos->second.counted) return;
        unhold(pos->second);
        pos->second.counted=false;
        if (ai(f)) it->second.pending.erase(pos->second.type);
        if (flying(f) && (f.LineElapsed&nodeTag) && it->second.nodes.erase(f.LineElapsed)) {
            if (auto* node=nodeOf(f,pos->second.type)) node->Placed=false;
        }
        --it->second.count;
        refresh(f.House);
    }
    static void forget(FactoryClass& f,bool keepProducer=false) {
        if (!keepProducer) untrack(f);
        if (!dispatched(f) && !ai(f) && !waiting(f) && f.CorePlacement!=2) return;
        auto it=active.find(f.House);
        if (it==active.end()) return;
        const auto pos=it->second.orders.find(f.Fetch_ID());
        if (pos==it->second.orders.end() || pos->second.order!=&f) return;
        if (f.LineProbe==deployment) refresh(f.House);
        release(f);
        unhold(pos->second);
        unlink(pos->second);
        it->second.orders.erase(pos);
        if (it->second.orders.empty()) active.erase(it);
    }
    static Cell targetOf(const FactoryClass& f) {
        return Cell(short(f.LineElapsed&65535),short((f.LineElapsed>>16)&0x3fff));
    }
    // Only on a placement click or an AI search. Compare actual footprints (including
    // irregular foundations) with this house's outstanding destinations.
    static bool reserved(BuildingClass& b,Cell target) {
        auto owner=active.find(b.House);
        if (owner==active.end()) return false;
        auto* cells=Placing::Selected(b)->Occupy_List(true);
        if (!cells || *cells==REFRESH_EOL) return true;
        for (auto& [id,trip]:owner->second.orders) {
            auto& f=*trip.order;
            if (f.CorePlacement!=2 && !waiting(f) && (!trip.counted ||
                (f.LineProbe!=travel && f.LineProbe!=deployHere && f.LineProbe!=restoreUnit))) continue;
            if (!f.Get_Object() || f.Get_Object()==&b) continue;
            auto* site=static_cast<BuildingClass*>(f.Get_Object());
            auto* occupied=Placing::Selected(*site)->Occupy_List(true);
            if (!occupied) continue;
            const auto pos=f.CorePlacement==2 && !waiting(f) ?
                Cell(short(f.CoreTarget&65535),short((f.CoreTarget>>16)&0x3fff)) : targetOf(f);
            for (int i=0;i<4096 && cells[i]!=REFRESH_EOL;++i)
                for (int j=0;j<4096 && occupied[j]!=REFRESH_EOL;++j)
                    if (target+cells[i]==pos+occupied[j]) return true;
        }
        return false;
    }
    static bool postpone(FactoryClass& f,BuildingClass& b,Cell target) {
        if (ai(f)) return false; // Native AI uses its yard placement timer.
        f.LineFrame=Frame;
        if (!waiting(f)) {
            f.LineProbe=waitingExit;
            f.LineElapsed=packed(target);
            b.ClearSidebarTabObject();
            index(f);
            refresh(f.House);
        }
        return true;
    }
    static bool launch(FactoryClass& f,BuildingClass* yard,Cell target,bool node=false) {
        if (making(f) && f.CorePlacement==1) {
            auto* b=dynamic_cast<BuildingClass*>(f.Get_Object());
            if (!b || !b->Class || !f.House || b->House!=f.House || !b->IsInLimbo || f.IsSuspended ||
                (yard && yard->House!=f.House) || !valid(target) || !valid(destination(*b,target)) ||
                reserved(*b,target) || !Placing::Selected(*b)->Legal_Placement(target,f.House)) return false;
            const auto* selected=Placing::Selected(*b);
            if (selected!=b->Class) {
                YR_CorePlanV1 cfg{};
                YR_CoreTimingV1 timing{};
                if (!plan(*f.House,*selected,cfg,nullptr,&timing) || !carrier(cfg)) return false;
                const int duration=CoreFrames(*f.House,*selected,cfg.build_frames,timing.build_bonus!=0);
                if (f.LineInterval) f.LineInterval=duration;
                else f.LineFrame=duration;
            }
            f.CoreTarget=packed(target);
            f.CorePlacement=2;
            ProductionIndex::ClockChanged(f);
            b->ClearSidebarTabObject();
            f.IsDifferent=true;
            index(f);
            refresh(f.House);
            return true;
        }
        if (!making(f) || !f.Has_Completed() || f.Balance || !f.Object || f.Object->Fetch_RTTI()!=RTTI_BUILDING ||
            !f.House || (yard && f.House!=yard->House) || !valid(target)) return false;
        auto& b=*static_cast<BuildingClass*>(f.Get_Object());
        YR_CorePlanV1 cfg{};
        YR_CoreRouteV1 route{};
        int32_t source=-1;
        YR_CoreOptionsV1 options{};
        auto* form=Placing::Selected(b);
        if (!form || b.House!=f.House || !b.IsInLimbo || !plan(*f.House,*form,cfg,&route,nullptr,&source,&options) ||
            reserved(b,target) || !form->Legal_Placement(target,f.House)) return false;
        auto dest=destination(b,target);
        auto* type=carrier(cfg);
        if (!type || !valid(dest)) return false;
        if (!yard && f.CoreProducerID>=0) {
            // Recover the accepted shared producer without repeating the
            // all-building candidate query on confirmation or retry.
            auto* entry=TargetTracker.Find_Index(f.CoreProducerID);
            auto* prior=entry ? dynamic_cast<BuildingClass*>(entry->Data) : nullptr;
            if (prior && prior->Fetch_ID()==f.CoreProducerID && prior->House==f.House) yard=prior;
        }
        auto* door=route.edge || options.paradrop ? nullptr : Lines::CoreExit(*f.House,yard,*b.Class,target,&route);
        if (!door && !route.edge && !options.paradrop) return postpone(f,b,target);
        std::unique_ptr<FootClass> u(static_cast<FootClass*>(type->Create_One_Of(f.House)));
        std::unique_ptr<AircraftClass> transport;
        if (options.paradrop) {
            auto transportPlan=cfg;
            std::memcpy(transportPlan.vehicle,options.transport,sizeof transportPlan.vehicle);
            auto* plane=carrier(transportPlan);
            if (plane) transport.reset(static_cast<AircraftClass*>(plane->Create_One_Of(f.House)));
            if (transport) {
                transport->IsALoaner=true;
                transport->Passenger=true;
                transport->NumParadropsLeft=5;
            }
        }
        const bool nativeYard=ai(f);
        bool released=false;
        if (u && (route.edge || transport)) {
            int edge=f.House->Control.Edge;
            if (unsigned(edge)>3) edge=f.House->FUN_0050DA80();
            auto entry=Map.Calculated_Cell(SourceType(edge),CELL_NONE,CELL_NONE,SPEED_WINGED,true,MZONE_NORMAL);
            if (entry!=CELL_NONE && unsigned(entry.X)<MAP_CELL_W && unsigned(entry.Y)<MAP_CELL_H) {
                ++ScenarioInit;
                auto* flyer=transport ? static_cast<FootClass*>(transport.get()) : u.get();
                {
                    EdgeEntry guard(transport ? nullptr : flyer);
                    released=flyer->Unlimbo(Coord(entry),DIR_N);
                }
                --ScenarioInit;
                if (released) {
                    auto* flightType=flyer->Techno_Type_Class();
                    const int height=flightType->Fetch_RTTI()==RTTI_AIRCRAFTTYPE ? flightType->GetFlightLevel() : flightType->JumpjetHeight;
                    flyer->Set_Height(height>0 ? height : 0);
                }
            }
        } else if (u && door) {
            const bool flying=type->Fetch_RTTI()==RTTI_AIRCRAFTTYPE || IsEqualCLSID(type->Locomotor,CLSID_JumpjetLocomotion);
            // Native vehicle factories retain door/radio drive-out. Other
            // producers use the configured exit and connected fallback cells.
            if (!flying && !LineJob::NeedsNearby(*door,*type)) {
                if (door->Get_Mission()!=MISSION_UNLOAD && door->MissionQueue!=MISSION_UNLOAD && door->HasFreeLink()) {
                    // A detached core is not a native factory product, so a
                    // rejected drive-out must restore its insertion scope here.
                    const int insertion=ScenarioInit;
                    released=door->Exit_Object(u.get(),CELL_NONE)==2;
                    ScenarioInit=insertion;
                }
            } else released=LineJob::ExitNearby(*door,*u,true,flying ? nullptr : &dest);
        }
        if ((nativeYard && (!yard || yard->Factory!=&f)) || ProductionIndex::ProductFactory(b)!=&f ||
            f.Get_Object()!=&b || f.House!=b.House || (u && u->House!=f.House)) return false;
        if (!released) return postpone(f,b,target);
        auto order=std::make_unique<FactoryClass>();
        // Freeze the actual building on the trip. The ordered identity and
        // producer remain unchanged for retries, refunds and lane release.
        std::unique_ptr<BuildingClass> replacement;
        if (form!=b.Class) {
            replacement.reset(static_cast<BuildingClass*>(form->Create_One_Of(f.House)));
            if (!replacement) return false;
            replacement->PurchasePrice=b.PurchasePrice;
        }
        const int producer=f.CoreProducerID;
        if (!f.Completed()) return false;
        if (ai(f)) forget(f);
        // Keep the retry marker through the deferred lane cleanup so it
        // cannot clear a newer cursor. Set resets it on the next order.
        if (!waiting(f)) f.LineProbe=-1;
        b.ClearSidebarTabObject();
        if (replacement) {
            order->Set(*replacement.release());
            Placing::Discard(&b);
        } else order->Set(b);
        order->Production.Set_Stage(0);
        order->LineProbe=travel;
        order->LineFrame=u->Fetch_ID();
        order->LineElapsed=packed(target)|(node ? nodeTag : 0);
        order->LineInterval=1; // 1 = en route, 2 + remaining height = landing
        order->CoreProducerID=producer;
        ProductionIndex::ClockChanged(*order);
        if (transport) {
            transport->Cargo.Attach(u.get());
            u->Transporter=transport.get();
            u->IsInTransport=true;
            transport->Ammo=1;
            transport->Assign_Target(&Map[dest]);
            transport->Assign_Destination(&Map[dest],true);
            transport->QueueMission(MISSION_PARADROP_APPROACH,true);
            transport.release();
        }
        index(*order,u.get());
        order.release();
        auto* vehicle=u.release();
        if (vehicle->IsTethered) vehicle->Assign_Archive_Target(&Map[dest]);
        else {
            vehicle->Assign_Destination(&Map[dest],true);
            vehicle->QueueMission(MISSION_MOVE,true);
        }
        auto fx=effects.find(BuildingTypes[source]);
        if (fx!=effects.end()) {
            // Only the initial ownership handoff runs these entries. A retry,
            // manual movement or a restored trip must never reapply effects.
            auto identity=YR::Common::Reference(*vehicle);
            for (const auto& item:fx->second) {
                if (YR::Common::Resolve(identity).object!=vehicle) break;
                if (item.phobos) ApplyPhobosEffect(*vehicle,item.name.c_str());
                else ApplyObservation(*vehicle,item.name.c_str());
            }
        }
        return true;
    }
    static bool retryDue(const FactoryClass& f) {
        return Frame<f.LineFrame || std::int64_t(Frame)-f.LineFrame>=15;
    }
    static void retry(FactoryClass& f) {
        auto* h=f.House;
        auto* obj=f.Get_Object();
        if (!obj || !h || obj->Fetch_RTTI()!=RTTI_BUILDING) { forget(f); return; }
        auto& b=*static_cast<BuildingClass*>(obj);
        const int objectId=b.Fetch_ID();
        const bool local=f.LineInterval!=0;
        BuildingClass* yard=nullptr;
        f.LineFrame=Frame;
        if (local) {
            auto placement=Lines::ReadyBuilding(*h,objectId,true);
            if (placement.factory!=&f || !placement.producer || placement.producer->Fetch_RTTI()!=RTTI_BUILDING) return;
            yard=static_cast<BuildingClass*>(placement.producer);
        } else if (h->Fetch_Factory(RTTI_BUILDINGTYPE,b.Class->Naval,b.Class->BuildCat)!=&f) return;
        const auto id=b.Class->HeapID;
        const bool naval=b.Class->Naval;
        if (!launch(f,yard,targetOf(f))) {
            if (ProductionIndex::ProductFactory(b)!=&f) return;
            // An intervening obstacle at the destination revokes only the
            // proposed site. Return the fully paid product to the ready state.
            forget(f,true);
            f.LineProbe=fabrication;
            f.LineFrame=local ? -1 : 1;
            f.LineElapsed=local ? f.LineInterval : 1;
            f.IsDifferent=true;
            if (h==PlayerPtr) VoxClass::Play("EVA_CannotDeployHere",-1,-1);
            refresh(h);
            return;
        }
        if (f.Get_Object()) return; // Still waiting for a physical exit.
        if (local) Lines::Placed(*h,objectId);
        else h->Abandon_Production(RTTI_BUILDING,id,naval,false,true);
    }
    static int rank(const HouseClass& h,const Cell&,int i,int start) {
        const int n=h.Base.InnerCells.Count();
        return n ? (i+n-start)%n : i;
    }
    // The native picker has no exclusion predicate. Reuse its spacing,
    // height and ownership checks with at most four alternative rankings
    // per failed search, never a new scan of map cells or world objects.
    static Cell findTarget(BuildingClass& b,Cell preferred,Cell exclude,int& cursor) {
        auto& h=*b.House;
        const auto usable=[&](Cell at) {
            return at!=CELL_NONE && at!=exclude && valid(at) && valid(destination(b,at)) &&
                b.Class->Legal_Placement(at,&h) && !reserved(b,at);
        };
        const bool node=usable(preferred);
        if (node && B2::Choose(YR_B2_PREFER_NODE,h.HeapID,b.Class->HeapID,preferred.X,preferred.Y,1))
            return preferred;
        if (b.Class->Naval && (!h.ConYards.Count() || !h.FirstBuildableFromArray(Rule->Shipyard))) return CELL_NONE;
        auto at=h.Where_To_Place_Building(b.Class,HouseClass::Base_Cell_Weight_By_Distance,-1);
        if (usable(at)) return at;
        if (node) return preferred;
        if (b.Class->Naval || h.Base.PlacementCenter==CELL_NONE ||
            b.Class->FactoryRules.PrefersCenter(b.Class->IsCloakGenerator)) return CELL_NONE;
        const int n=h.Base.InnerCells.Count();
        for (int i=0;i<4 && i<n;++i) {
            if (cursor>=n) cursor=0;
            at=h.Where_To_Place_Building(b.Class,rank,cursor++);
            if (usable(at)) return at;
        }
        return CELL_NONE;
    }
    static int launchAI(FactoryClass& f,BuildingClass& yard) {
        auto* h=f.House;
        auto* b=static_cast<BuildingClass*>(f.Get_Object());
        if (!b || !h || h!=yard.House || b->House!=h || !b->Class) return 0;
        const auto* rules=Phase3Rules::Base();
        const int timeout=rules && (rules->present & YR_BASE_RULES_PLACEMENT_TIMEOUT)
            ? rules->placement_timeout : 600;
        const auto remaining=SiteValues::PlacementWait(timeout,Frame,f.LineFrame);
        if (remaining<=0) {
            if (b->Class->Naval) h->NodeLogic_1F0=false;
            f.Abandon();
            return 0;
        }
        const auto id=StructType(b->Class->HeapID);
        const int node=h->Base.Next_Buildable_Index(id);
        const auto preferred=node>=0 ? h->Base.Nodes[node].CellID : CELL_NONE;
        auto owner=active.find(h);
        if (owner==active.end()) return 15;
        auto it=owner->second.orders.find(f.Fetch_ID());
        if (it==owner->second.orders.end()) return 15;
        // The yard owns both phases. During fabrication the accepted
        // footprint is reserved by CoreTarget and restored by index().
        // Revalidate at dispatch because a different house can obstruct it.
        const Cell requested=f.CorePlacement==2 ?
            Cell(short(f.CoreTarget&65535),short((f.CoreTarget>>16)&0x3fff)) : preferred;
        const auto target=findTarget(*b,requested,CELL_NONE,it->second.cursor);
        const auto retry=[&](bool exit) {
            const auto* api=Policies::Tail<YR_CoreDispatchV1>(YR_CORE_POLICY_SERVICE);
            if (api && api->retry) return (std::max)(1,api->retry(exit,remaining));
            return int((std::min)(remaining,exit ? 15LL : 90LL));
        };
        if (target==CELL_NONE) return retry(false);
        if (needsPlacement(f)) {
            YR_CorePlanV1 cfg{};
            YR_CoreTimingV1 timing{};
            if (!plan(*h,*b->Class,cfg,nullptr,&timing) || !launch(f,&yard,target))
                return retry(true);
            f.LineFrame=CoreFrames(*h,*b->Class,cfg.build_frames,timing.build_bonus!=0);
            return 1;
        }
        if (!launch(f,&yard,target,node>=0)) return retry(true);
        if (h->BuildStructure==id) h->BuildStructure=STRUCT_NONE;
        if (node>=0 && node<h->Base.Nodes.Count()) {
            auto& entry=h->Base.Nodes[node];
            if (entry.Type==id && entry.CellID==preferred) {
                entry.CellID=target;
                entry.Placed=true;
            }
        }
        return 0;
    }
    static BaseNodeClass* nodeOf(FactoryClass& f,int type) {
        if (!(f.LineElapsed&nodeTag)) return nullptr;
        auto* node=f.House->Base.Get_Node(targetOf(f));
        return node && node->Type==type ? node : nullptr;
    }
    static Trip* carrierTrip(const TechnoClass& actor) {
        if (flights.empty() || !actor.House) return nullptr;
        auto it=flights.find(actor.Fetch_ID());
        if (it==flights.end() || it->second->unit!=&actor) return nullptr;
        auto& f=*it->second->order;
        return f.House==actor.House && f.Get_Object() && f.Get_Object()->House==f.House && RulesActive()
            ? it->second : nullptr;
    }
    static Trip* controlled(const TechnoClass& actor) {
        auto* trip=carrierTrip(actor);
        if (!trip || !actor.House->Is_Human_Player()) return nullptr;
        auto& f=*trip->order;
        // Selection is local to an unrecorded single-player session. A hotkey
        // can arrive before the next house tick sees the new selection.
        return f.LineProbe==manual || f.LineProbe==deployHere ||
            (f.LineProbe==travel && actor.House==PlayerPtr && actor.IsSelected) ? trip : nullptr;
    }
    static bool ready(const TechnoClass& u) {
        return u.IsActive && u.Strength>0 && !u.IsInLimbo && !u.Transporter &&
            !u.IsCrashing && !u.IsSinking && !u.IsFalling && !u.Parachute && !u.IsUnderEMP();
    }
    static bool holdFlight(const FootClass& u) {
        auto* trip=carrierTrip(u);
        if (!trip || !ready(u)) return false;
        auto& f=*trip->order;
        // One owner of vertical movement. Native landing otherwise reserves
        // the footprint a second time or diverts an airport-bound carrier.
        return f.LineInterval>1 || (f.LineProbe==manual && !u.NavCom &&
            u.Get_Mission()==MISSION_GUARD && u.MissionQueue==MISSION_NONE);
    }
    static void stop(FootClass& u) {
        u.Assign_Destination(nullptr,true);
        u.QueueMission(MISSION_GUARD,true);
        u.Commence();
    }
    static void handOver(FactoryClass& f,FootClass& u) {
        f.LineInterval=1;
        if (!f.House->Is_Human_Player()) {
            f.LineProbe=travel;
            return;
        }
        f.LineProbe=manual;
        stop(u);
    }
    static bool clear(FootClass& u,BuildingClass& b,Cell target) {
        // A ground carrier can enter its target cell before the driving
        // track finishes. Exclude its own track just as native deploy does.
        // Only Drive restores track bits on MARK_DOWN. Use the actual
        // locomotor, since a unit's type can differ during a temporary swap.
        IPersistPtr persist(u.Locomotion);
        CLSID loco{};
        const bool driving=persist && SUCCEEDED(persist->GetClassID(&loco)) && loco==CLSID_DriveLocomotion;
        u.Mark(MARK_UP);
        if (driving) u.Locomotion->Mark_All_Occupation_Bits(MARK_UP);
        const bool free=b.Can_Enter_Cell(&Map[target],FACING_NONE,-1,nullptr,false)==MOVE_OK;
        if (driving) u.Locomotion->Mark_All_Occupation_Bits(MARK_DOWN);
        u.Mark(MARK_DOWN);
        return free;
    }
    static bool deploy(TechnoClass& actor,HouseClass* sender) {
        auto* trip=controlled(actor);
        if (!trip) return false;
        auto& f=*trip->order;
        auto& u=*trip->unit;
        if (sender!=f.House || !ready(u) || f.LineProbe==deployHere) return true;
        auto& b=*static_cast<BuildingClass*>(f.Get_Object());
        const Cell target=u.Get_Coord().As_Cell()-destination(b,Cell(0,0));
        if (!valid(target) || !valid(destination(b,target)) || reserved(b,target) || !clear(u,b,target)) {
            if (f.LineProbe==travel) handOver(f,u);
            if (f.House==PlayerPtr) VoxClass::Play("EVA_CannotDeployHere",-1,-1);
            return true;
        }
        f.LineElapsed=packed(target);
        f.LineInterval=1;
        f.LineProbe=deployHere;
        stop(u);
        return true;
    }
    static void interrupt(TechnoClass& actor,HouseClass* sender) {
        // The native move/stop/attack/scatter command supplies the next
        // mission. Do not queue a guard after it or keep descending.
        if (auto* trip=controlled(actor); trip && sender==actor.House) {
            trip->order->LineProbe=manual;
            trip->order->LineInterval=1;
            if (actor.Fetch_RTTI()==RTTI_AIRCRAFT) {
                // A new move must not cross a cell on the previous route.
                trip->previousFlight=actor.Get_Coord();
                trip->seenFlight=true;
            }
        }
    }
    static void remove(Trip& trip) {
        // A destroyed unit's ID may be reused before the next tick or save.
        auto& f=*trip.order;
        flights.erase(f.LineFrame);
        f.LineFrame=-1;
        trip.unit=nullptr;
        release(f);
    }
    static void unlink(const Trip& trip) {
        auto& f=*trip.order;
        if (flying(f) && f.LineFrame>=0) flights.erase(f.LineFrame);
    }
    static bool recoverAI(Trip& trip,BuildingClass& b,Cell target,Cell dest) {
        auto& f=*trip.order;
        auto& u=*trip.unit;
        const auto cell=u.Get_Coord().As_Cell();
        const int x=cell.X-dest.X,y=cell.Y-dest.Y;
        const int distance=x*x+y*y;
        if (trip.lastProgress<0 || Frame<trip.lastProgress || distance<trip.bestDistance || f.LineInterval>1) {
            trip.bestDistance=distance;
            trip.lastProgress=Frame;
        }
        const bool stalled=std::int64_t(Frame)-trip.lastProgress>=300;
        if (distance && !stalled) return false;
        // Only the native footprint can identify friendly mobile occupants
        // to scatter. Flush can remove the unit or change its owner.
        u.Mark(MARK_UP);
        const int occupied=b.Class->Flush_For_Placement(target,b.House);
        if (trip.unit==&u && !u.IsInLimbo) u.Mark(MARK_DOWN);
        if (trip.unit!=&u || f.Get_Object()!=&b || u.House!=f.House || b.House!=f.House || u.IsInLimbo) return true;
        if (!stalled && occupied==1) return true;
        if (!stalled && !occupied && clear(u,b,target)) return false;
        if (stalled) trip.lastProgress=Frame;
        if (Frame>=trip.nextSearch) {
            trip.nextSearch=std::int64_t(Frame)+90;
            const auto alternate=findTarget(b,CELL_NONE,target,trip.cursor);
            if (alternate!=CELL_NONE) {
                auto* node=nodeOf(f,trip.type);
                auto& nodes=active.at(f.House).nodes;
                nodes.erase(f.LineElapsed);
                if (node) node->CellID=alternate;
                f.LineElapsed=packed(alternate)|(node ? nodeTag : 0);
                if (node) nodes[f.LineElapsed]=trip.type;
                f.LineInterval=1;
                trip.lastProgress=-1;
                dest=destination(b,alternate);
            } else if (!stalled) return true;
        } else if (!stalled) return true;
        u.Assign_Destination(&Map[dest],true);
        u.QueueMission(MISSION_MOVE,true);
        return true;
    }
    static void move(Trip& trip,BuildingClass& b,const YR_CorePolicyV1& p) {
        auto& f=*trip.order;
        auto& u=*trip.unit;
        if (f.LineProbe==manual) {
            // An aircraft core has no airport to return to. Hold at the
            // player's move cell until another order or an explicit deploy.
            if (u.Fetch_RTTI()==RTTI_AIRCRAFT && ready(u) && u.NavCom &&
                u.Get_Mission()==MISSION_MOVE && u.NavCom->Fetch_RTTI()==RTTI_CELL) {
                const auto now=u.Get_Coord();
                const auto goal=u.NavCom->Center_Coord();
                if (now.As_Cell()==goal.As_Cell() || (trip.seenFlight &&
                    CrossedCell(trip.previousFlight.X,trip.previousFlight.Y,now.X,now.Y,goal.X,goal.Y)))
                    stop(u);
                trip.previousFlight=now;
                trip.seenFlight=true;
            }
            return;
        }
        if (f.LineProbe==travel && f.House==PlayerPtr && u.IsSelected && !u.IsInLimbo) {
            handOver(f,u);
            return;
        }
        const Cell target=targetOf(f);
        const auto dest=destination(b,target);
        if (!valid(target) || !valid(dest)) return;
        if (f.LineProbe==restoreUnit) {
            // A rejected insertion can block restoration too. Keep the same
            // vehicle, paid product and quota slot through this saved phase.
            if (!u.IsInLimbo || (Frame%8==0 && u.Unlimbo(Map[dest].Center_Coord(),DIR_N))) handOver(f,u);
            return;
        }
        if (!ready(u)) return;
        if (Frame%30==0 && !f.House->Is_Human_Player() && recoverAI(trip,b,target,dest)) return;
        const auto now=u.Get_Coord();
        const auto center=Map[dest].Center_Coord();
        const bool aircraft=u.Fetch_RTTI()==RTTI_AIRCRAFT;
        const bool crossed=aircraft && trip.seenFlight && CrossedCell(trip.previousFlight.X,trip.previousFlight.Y,
            now.X,now.Y,center.X,center.Y);
        trip.previousFlight=now;
        trip.seenFlight=true;
        if (now.As_Cell()!=dest && !crossed && f.LineInterval==1) {
            if (!u.NavCom && Frame%15==0) {
                u.Assign_Destination(&Map[dest],true);
                u.QueueMission(MISSION_MOVE,true);
            }
            return;
        }
        YR_CorePlanV1 cfg{};
        YR_CoreTimingV1 timing{};
        if (!plan(*b.House,*b.Class,cfg,nullptr,&timing)) return;
        if (!clear(u,b,target)) { handOver(f,u); return; }
        if (aircraft && crossed && now.As_Cell()!=dest) {
            // Pin a fast flyover to its accepted cell before vertical landing.
            auto at=center;
            at.Z=now.Z;
            u.Mark(MARK_UP);
            u.Set_Coord(at);
            u.Mark(MARK_DOWN);
        }
        if (cfg.land_first && (u.Fetch_RTTI()==RTTI_AIRCRAFT || IsEqualCLSID(u.Techno_Type_Class()->Locomotor,CLSID_JumpjetLocomotion))) {
            auto pos=Map[dest].Center_Coord();
            const int remaining=p.descend(f.LineInterval==1 ? u.Get_Coord().Z-pos.Z : f.LineInterval-2);
            f.LineInterval=remaining+2;
            pos.Z+=remaining;
            u.Mark(MARK_UP);
            u.Set_Coord(pos);
            u.Mark(MARK_DOWN);
            if (remaining) return;
        }
        auto old=u.Get_Coord();
        if (!u.Limbo() || trip.unit!=&u || f.Get_Object()!=&b) return;
        b.QueueMission(MISSION_CONSTRUCTION,false);
        b.Commence();
        const bool placed=b.Unlimbo(Coord(target),DIR_N);
        if (trip.unit!=&u || f.Get_Object()!=&b) return;
        if (!placed) {
            f.LineInterval=1;
            f.LineProbe=restoreUnit;
            if (u.Unlimbo(old,DIR_N) && trip.unit==&u) handOver(f,u);
            return;
        }
        flights.erase(f.LineFrame);
        if (f.LineElapsed&nodeTag) active.at(f.House).nodes.erase(f.LineElapsed);
        trip.unit=nullptr;
        f.LineProbe=deployment;
        f.LineFrame=CoreFrames(*b.House,*b.Class,cfg.deploy_frames,timing.deploy_bonus!=0);
        f.LineInterval=1;
        f.LineElapsed=0;
        f.IsSuspended=false;
        if (f.LineFrame<=0) f.Production.Set_Stage(FactoryClass::STEP_COUNT);
        update(f);
        if (u.Techno_Type_Class()->DeploySound!=-1) VocClass::PlayAt(u.Techno_Type_Class()->DeploySound,b.Get_Coord(),nullptr);
        u.Delete_Me();
    }
    static bool tick(Trip& trip,const YR_CorePolicyV1& p) {
        auto& f=*trip.order;
        auto* obj=f.Get_Object();
        if (!obj) return false;
        if (obj->Fetch_RTTI()!=RTTI_BUILDING || !f.House || obj->House!=f.House) {
            f.Detach(obj);
            return false;
        }
        auto& b=*static_cast<BuildingClass*>(obj);
        if (flying(f)) {
            auto* u=trip.unit;
            if (!u || u->House!=f.House || !u->IsActive || u->Strength<=0 || !b.IsInLimbo) {
                if (b.IsInLimbo && !f.House->Is_Human_Player() && b.Class->Naval) f.House->NodeLogic_1F0=false;
                f.Detach(&b);
                if (b.IsInLimbo) b.Delete_Me();
                return false;
            }
            move(trip,b,p);
        } else if (!b.IsInLimbo && f.LineElapsed<f.LineFrame) {
            const int next=p.stage(++f.LineElapsed,f.LineFrame);
            if (next!=f.Production.Fetch_Stage()) {
                f.Production.Set_Stage(next);
                update(f);
            }
            f.IsDifferent=true;
        }
        return true;
    }
};

bool Fabricating(const FactoryClass& f) { return Job::making(f); }
OrderState InspectOrder(const FactoryClass& f) { return Job::inspect(f); }
bool NeedsPlacement(const FactoryClass& f) { return f.Get_Object() && Job::needsPlacement(f); }
bool Blocked(const HouseClass& h,const TechnoTypeClass& t,const TechnoClass* producer) {
    if (t.Fetch_RTTI()!=RTTI_BUILDINGTYPE) return false;
    if (const auto* view=RuleViews::Type(&t);view && view->limbo_build) return false;
    Job::bindHolds(h);
    return holds.contains(lane(h,static_cast<const BuildingTypeClass&>(t),producer));
}
bool AwaitingExit(const FactoryClass& f) { return Job::waiting(f); }
void Producer(FactoryClass& f,const BuildingClass& b) {
    if (Job::making(f) && f.Get_House()==b.House) Job::track(f,b.Fetch_ID());
}
void ProducerProgress(const BuildingClass& b,bool independent,int& first,int& second) {
    if (producers.empty()) return;
    auto it=producers.find(b.Fetch_ID());
    if (it==producers.end() || it->second.owner!=b.House) return;
    const auto& bars=it->second;
    for (int lane=0;lane<2;++lane) {
        const auto& values=bars.values[lane];
        if (values.empty()) continue;
        auto& slot=independent || !lane ? first : second;
        if (*values.rbegin()>slot) slot=*values.rbegin();
    }
}
bool Delivery(const FactoryClass& f) { return Job::dispatched(f); }
int DeliveryStage(const FactoryClass& f) { return Job::progress(f); }
bool Advance(FactoryClass& f) { return Job::advance(f); }
void Bind(FactoryClass& f) { Job::bind(f,false); }
bool BindLine(FactoryClass& f) { return Job::bind(f,true); }
void BindYard(FactoryClass& f) { Job::bind(f,false,true); }
bool Yard(const FactoryClass& f) { return Job::ai(f); }
bool PendingYard(const HouseClass& h,int type) {
    auto owner=active.find(&h);
    return owner!=active.end() && owner->second.pending.contains(type);
}
bool ReservedNode(const HouseClass& h,int type,Cell at) {
    auto owner=active.find(&h);
    if (owner==active.end() || owner->second.nodes.empty() || at.X<0 || at.Y<0) return false;
    auto node=owner->second.nodes.find(packed(at)|nodeTag);
    return node!=owner->second.nodes.end() && node->second==type;
}
int LaunchAI(FactoryClass& f,BuildingClass& yard) { return Job::launchAI(f,yard); }
bool Launch(FactoryClass& f,BuildingClass* yard,Cell pos) { return !Job::waiting(f) && Job::launch(f,yard,pos); }
void Forget(FactoryClass& f) { Job::forget(f); }
void Released(FactoryClass& f) { Job::untrack(f); Job::release(f); }
void Forget(const HouseClass& h) {
    if (notice.owner==&h) notice={};
    auto it=active.find(&h);
    if (it==active.end()) return;
    // Teardown only. Every reverse flight link into this house's map
    // must be erased before its Trip nodes are destroyed.
    for (auto& [id,trip]:it->second.orders) { unhold(trip); Job::unlink(trip); }
    active.erase(it);
}
void ResetRules() { ++rules; carriers.clear(); effects.clear(); notice={}; }
void BindEffects(const YR_SidebarConfigV2& cfg,const BuildingTypeClass& type,YR_EntryExistsV1 has) {
    if (!cfg.read || !service()) return;
    const auto* api=Policies::Tail<YR_CoreDispatchV1>(YR_CORE_POLICY_SERVICE);
    if (!api || !api->launch_effects) return;
    std::vector<LaunchEffect> plan;
    api->launch_effects(&cfg,has,type.Name(),&plan,[](void* context,const char* id,int32_t kind) {
        if (id && *id && unsigned(kind)<=1 && strnlen_s(id,64)<64)
            static_cast<std::vector<LaunchEffect>*>(context)->push_back({id,kind!=0});
    });
    if (plan.empty()) effects.erase(&type);
    else effects.insert_or_assign(&type,std::move(plan));
}
std::uint64_t RuleRevision() { return rules; }
void Clear() { flights.clear(); active.clear(); producers.clear(); holds.clear(); ResetRules(); }
void Restore(FactoryClass& f) { Job::index(f); }
void Reconnect(UnitClass& u) {
    if (flights.empty()) return;
    auto it=flights.find(u.Fetch_ID());
    if (it!=flights.end() && it->second->order->Get_House()==u.House) it->second->unit=&u;
}
void Removed(const TechnoClass& u) {
    if (!producers.empty() && u.Fetch_RTTI()==RTTI_BUILDING) Job::lostProducer(u);
    if (flights.empty()) return;
    auto it=flights.find(u.Fetch_ID());
    if (it!=flights.end() && it->second->unit==&u) Job::remove(*it->second);
}
bool Carrier(const TechnoClass& u) { return entering==&u || Job::carrierTrip(u)!=nullptr; }
bool HoldFlight(const FootClass& u) { return Job::holdFlight(u); }
bool CanDeploy(const TechnoClass& u) { return Job::controlled(u) && Job::ready(u); }
bool Deploy(TechnoClass& u,HouseClass* sender) { return Job::deploy(u,sender); }
void Commanded(TechnoClass& u,HouseClass* sender) { Job::interrupt(u,sender); }
void Tick(HouseClass& h) {
    auto it=active.find(&h);
    if (it==active.end()) return;
    const auto* p=service();
    if (!p) return;
    auto* orders=&it->second.orders;
    const int lastId=orders->rbegin()->first;
    for (auto pos=orders->begin();pos!=orders->end() && pos->first<=lastId;) {
        auto& trip=(pos++)->second;
        if (Job::ai(*trip.order)) continue; // Native yard owns its order.
        if (Job::waiting(*trip.order)) {
            if (!Job::consumeRetry(*trip.order)) continue;
            const int id=trip.order->Fetch_ID();
            Job::retry(*trip.order);
            // Dispatch, rejection or cancellation can retire the last node,
            // replace the entire owner entry and promote another order.
            it=active.find(&h);
            if (it==active.end()) return;
            orders=&it->second.orders;
            pos=orders->upper_bound(id);
            continue;
        }
        if (Job::tick(trip,*p)) continue;
        bool last=orders->size()==1;
        delete trip.order; // destructor unlinks from both indexes
        if (last) return;
    }
}
bool UsesCarrier(HouseClass& h,const TechnoTypeClass& t) {
    YR_CorePlanV1 cfg{};
    return plan(h,t,cfg) && carrier(cfg);
}
static int limit(HouseClass& h,const TechnoTypeClass& t) {
    YR_CorePlanV1 cfg{};
    return plan(h,t,cfg) && cfg.max_active>0 && carrier(cfg) ? cfg.max_active : 0;
}
bool Limited(HouseClass& h,const TechnoTypeClass& t) { return limit(h,t)>0; }
Capacity Slots(HouseClass& h,const TechnoTypeClass& t) {
    Capacity result{0,limit(h,t)};
    if (!result.limit) return {};
    if (auto it=active.find(&h);it!=active.end()) result.used=it->second.count;
    if (!h.Is_Human_Player()) return result;
    result.used+=Lines::CoreReservations(h);
    // One authority for admission, darkening and hover. Both fixed shared
    // lanes use the production index; no walk over jobs or FIFO entries.
    const auto count=[](FactoryClass* f) {
        return f ? int(f->Get_Object() && Fabricating(*f))+ProductionIndex::QueuedCores(*f) : 0;
    };
    auto* buildings=h.Fetch_Factory(RTTI_BUILDINGTYPE,false,0);
    auto* defenses=h.Fetch_Factory(RTTI_BUILDINGTYPE,false,5);
    result.used+=count(buildings);
    if (defenses!=buildings) result.used+=count(defenses);
    return result;
}
bool Darken(HouseClass& h,const TechnoTypeClass& t) {
    if (!Slots(h,t).full()) return false;
    auto* f=h.Fetch_Factory(RTTI_BUILDINGTYPE,t.Naval,static_cast<const BuildingTypeClass&>(t).BuildCat);
    return !f || (!f->Is_Currently_Producing(&t) && !f->Is_Queued(&t));
}
bool Full(HouseClass& h,const TechnoTypeClass& t,bool notify) {
    const auto status=Slots(h,t);
    if (!status.full()) return false;
    if (notify && PlayerPtr==&h && (notice.owner!=&h || notice.limit!=status.limit ||
        Frame<notice.frame || std::int64_t(Frame)-notice.frame>=90)) {
        notice={&h,Frame,status.limit};
        wchar_t text[80]{};
        swprintf_s(text,L"\u6838\u5fc3\u5efa\u9020\u6570\u91cf\u5df2\u8fbe\u4e0a\u9650\uff08%d/%d\uff09",status.used,status.limit);
        Session.Messages.Add_Message(nullptr,0,text,h.Scheme,
            TextPrintType(TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW),180,false);
    }
    return true;
}
}
#include <cctype>
#include "upgrade_work.inc"
