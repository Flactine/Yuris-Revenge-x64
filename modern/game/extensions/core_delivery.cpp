// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "core_delivery.h"
#include "core_policy.h"
#include "line_job.h"
#include "rules_session.h"
#include "service_lookup.h"
#include "../engine_production.h"
#include "globals.h"
#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "factory.h"
#include "house.h"
#include "houstype.h"
#include "ilocos.h"
#include "unittype.h"
#include "unit.h"
#include "cell.h"
#include "mouse.h"
#include "voc.h"
#include <map>
#include <memory>
#include <unordered_map>

namespace GameExtensions::Core {
namespace {
const YR_CorePolicyV1* service() {
    if (!RulesActive()) return nullptr;
    const auto* p=Lookup<YR_CorePolicyV1>(YR_CORE_POLICY_SERVICE,1);
    return p && p->plan && p->stage && p->due && p->descend ? p : nullptr;
}
bool plan(HouseClass& h,const TechnoTypeClass& t,YR_CorePlanV1& out) {
    if (t.Fetch_RTTI()!=RTTI_BUILDINGTYPE || !h.Class || !h.Is_Human_Player()) return false;
    auto& b=static_cast<const BuildingTypeClass&>(t);
    const auto* p=service();
    return p && !b.IsWall && !b.IsFirestormWall && !b.ToOverlay && !b.PowersUpBuilding[0] &&
        p->plan(int(h.Class->Side),b.HeapID,&out) && out.build_frames>0 && out.deploy_frames>=-1 &&
        *out.vehicle && !out.vehicle[sizeof(out.vehicle)-1];
}
// Type registry lookup only on admission/bind/launch, never in flight.
UnitTypeClass* carrier(const YR_CorePlanV1& p) {
    auto id=UnitTypeClass::From_Name(p.vehicle);
    auto* t=unsigned(id)<unsigned(UnitTypes.Count()) ? UnitTypes[id] : nullptr;
    return t && !t->DeploysInto && IsEqualCLSID(t->Locomotor,CLSID_JumpjetLocomotion) ? t : nullptr;
}
bool valid(Cell pos) {
    return unsigned(pos.X)<MAP_CELL_W && unsigned(pos.Y)<MAP_CELL_H &&
        Map.Is_Valid(pos) && Map.In_Local_Radar(pos,false) && Map[pos].CellID==pos;
}
Cell destination(BuildingClass& b,Cell target) {
    return b.Class->Width()>2 || b.Class->Height(false)>2 ? target+Cell(1,1) : target;
}
struct Trip {
    FactoryClass* order{};
    UnitClass* unit{};
};
// The owning factory is native and saved. These are disposable reverse links.
// Tick only the requesting house's dispatched orders in stable factory ID order.
std::unordered_map<HouseClass*,std::map<int,Trip>> active;
std::unordered_map<int,Trip*> flights;
constexpr int fabrication=-3, travel=-4, deployment=-5;
}

struct Job {
    // Tagged uses of the saved producer clock. The primary factory keeps
    // interval=0. After release an unqueued, zero-balance factory owns the
    // product. Its nonzero interval excludes ordinary production AI.
    static bool making(const FactoryClass& f) { return f.LineProbe==fabrication; }
    static bool dispatched(const FactoryClass& f) { return f.LineProbe==travel || f.LineProbe==deployment; }
    static void bind(FactoryClass& f) {
        auto* obj=f.Get_Object();
        if (!obj || !f.House || obj->Fetch_RTTI()!=RTTI_BUILDING || !obj->IsInLimbo) return;
        auto* t=static_cast<BuildingClass*>(obj)->Class;
        YR_CorePlanV1 cfg{};
        if (!t || f.House->Fetch_Factory(RTTI_BUILDINGTYPE,t->Naval,t->BuildCat)!=&f ||
            !plan(*f.House,*t,cfg) || !carrier(cfg)) return;
        f.LineProbe=fabrication;
        f.LineFrame=cfg.build_frames;
        f.LineElapsed=0;
    }
    static bool advance(FactoryClass& f) {
        if (!making(f)) return false;
        const auto* p=service();
        if (!p || !f.Object || !f.House || f.IsSuspended || f.LineElapsed<0 || f.LineElapsed>=f.LineFrame) return true;
        const int now=p->stage(f.LineElapsed,f.LineFrame);
        const int next=p->stage(f.LineElapsed+1,f.LineFrame);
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
        if (next!=now) f.IsDifferent=true;
        if (next==FactoryClass::STEP_COUNT) f.Suspend(false);
        return true;
    }
    static void index(FactoryClass& f,UnitClass* unit=nullptr) {
        if (!dispatched(f) || !f.House) return;
        auto& trip=active[f.House][f.Fetch_ID()];
        trip={&f,unit};
        if (f.LineProbe==travel) flights[f.LineFrame]=&trip;
    }
    static void forget(FactoryClass& f) {
        if (!dispatched(f)) return;
        auto it=active.find(f.House);
        if (it==active.end()) return;
        if (f.LineProbe==travel) flights.erase(f.LineFrame);
        it->second.erase(f.Fetch_ID());
        if (it->second.empty()) active.erase(it);
    }
    static Cell targetOf(const FactoryClass& f) {
        return Cell(short(f.LineElapsed&65535),short(unsigned(f.LineElapsed)>>16));
    }
    // Only on a placement click. Compare actual footprints (including
    // irregular foundations) with this house's outstanding destinations.
    static bool reserved(BuildingClass& b,Cell target) {
        auto owner=active.find(b.House);
        if (owner==active.end()) return false;
        auto* cells=b.Class->Occupy_List(true);
        if (!cells || *cells==REFRESH_EOL) return true;
        for (auto& [id,trip]:owner->second) {
            auto& f=*trip.order;
            if (f.LineProbe!=travel || !f.Get_Object()) continue;
            auto* site=static_cast<BuildingClass*>(f.Get_Object());
            auto* occupied=site->Class->Occupy_List(true);
            if (!occupied) continue;
            const auto pos=targetOf(f);
            for (int i=0;i<4096 && cells[i]!=REFRESH_EOL;++i)
                for (int j=0;j<4096 && occupied[j]!=REFRESH_EOL;++j)
                    if (target+cells[i]==pos+occupied[j]) return true;
        }
        return false;
    }
    static bool launch(FactoryClass& f,BuildingClass& yard,Cell target) {
        if (!making(f) || !f.Has_Completed() || f.Balance || !f.Object || f.Object->Fetch_RTTI()!=RTTI_BUILDING ||
            !f.House || f.House!=yard.House || !yard.Class || yard.IsInLimbo || !valid(target)) return false;
        auto& b=*static_cast<BuildingClass*>(f.Get_Object());
        YR_CorePlanV1 cfg{};
        if (!b.Class || b.House!=f.House || !b.IsInLimbo || !plan(*f.House,*b.Class,cfg) ||
            reserved(b,target) || !b.Class->Legal_Placement(target,f.House)) return false;
        auto dest=destination(b,target);
        auto* type=carrier(cfg);
        if (!type || !valid(dest)) return false;
        std::unique_ptr<UnitClass> u(static_cast<UnitClass*>(type->Create_One_Of(f.House)));
        if (!u || !LineJob::ExitNearby(yard,*u)) return false;
        auto order=std::make_unique<FactoryClass>();
        if (!f.Completed()) return false;
        f.LineProbe=-1;
        order->Set(b);
        order->Production.Set_Stage(0);
        order->LineProbe=travel;
        order->LineFrame=u->Fetch_ID();
        order->LineElapsed=int(target.X)|(int(target.Y)<<16);
        order->LineInterval=1; // 1 = en route, 2 + remaining height = landing
        index(*order,u.get());
        order.release();
        auto* vehicle=u.release();
        vehicle->Assign_Destination(&Map[dest],true);
        vehicle->QueueMission(MISSION_MOVE,true);
        return true;
    }
    static void move(Trip& trip,BuildingClass& b,const YR_CorePolicyV1& p) {
        auto& f=*trip.order;
        auto& u=*trip.unit;
        const Cell target=targetOf(f);
        const auto dest=destination(b,target);
        if (!valid(target) || !valid(dest)) return;
        if (u.IsInLimbo) {
            // A temporary obstruction can also prevent restoration after
            // a rejected Unlimbo. Never discard a paid vehicle on failure.
            if (f.LineInterval==2 && Frame%8==0) u.Unlimbo(Map[dest].Center_Coord(),DIR_N);
            return;
        }
        if (u.Get_Coord().As_Cell()!=dest && f.LineInterval==1) {
            if (!u.NavCom && Frame%15==0) {
                u.Assign_Destination(&Map[dest],true);
                u.QueueMission(MISSION_MOVE,true);
            }
            return;
        }
        YR_CorePlanV1 cfg{};
        if (!plan(*b.House,*b.Class,cfg)) return;
        u.Mark(MARK_UP);
        bool free=b.Class->Legal_Placement(target,b.House) &&
            b.Can_Enter_Cell(&Map[target],FACING_NONE,-1,nullptr,false)==MOVE_OK;
        u.Mark(MARK_DOWN);
        if (!free) { f.LineInterval=1; return; }
        if (cfg.land_first) {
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
        if (!u.Limbo()) return;
        b.QueueMission(MISSION_CONSTRUCTION,false);
        b.Commence();
        if (!b.Unlimbo(Coord(target),DIR_N)) {
            f.LineInterval=u.Unlimbo(old,DIR_N) ? 1 : 2;
            return;
        }
        flights.erase(f.LineFrame);
        trip.unit=nullptr;
        f.LineProbe=deployment;
        f.LineFrame=cfg.deploy_frames<0 ? b.Time_To_Build() : cfg.deploy_frames;
        f.LineInterval=1;
        f.LineElapsed=0;
        f.IsSuspended=false;
        if (f.LineFrame<=0) f.Production.Set_Stage(FactoryClass::STEP_COUNT);
        if (u.Class->DeploySound!=-1) VocClass::PlayAt(u.Class->DeploySound,b.Get_Coord(),nullptr);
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
        if (f.LineProbe==travel) {
            auto* u=trip.unit;
            if (!u || u->House!=f.House || !u->IsActive || u->Strength<=0 || !b.IsInLimbo) {
                f.Detach(&b);
                if (b.IsInLimbo) b.Delete_Me();
                return false;
            }
            move(trip,b,p);
        } else if (!b.IsInLimbo && f.LineElapsed<f.LineFrame) {
            f.Production.Set_Stage(p.stage(++f.LineElapsed,f.LineFrame));
            f.IsDifferent=true;
        }
        return true;
    }
};

bool Fabricating(const FactoryClass& f) { return Job::making(f); }
bool Delivery(const FactoryClass& f) { return Job::dispatched(f); }
bool Advance(FactoryClass& f) { return Job::advance(f); }
void Bind(FactoryClass& f) { Job::bind(f); }
bool Launch(FactoryClass& f,BuildingClass& yard,Cell pos) { return Job::launch(f,yard,pos); }
void Forget(FactoryClass& f) { Job::forget(f); }
void Clear() { flights.clear(); active.clear(); }
void Restore(FactoryClass& f) { Job::index(f); }
void Reconnect(UnitClass& u) {
    if (flights.empty()) return;
    auto it=flights.find(u.Fetch_ID());
    if (it!=flights.end() && it->second->order->Get_House()==u.House) it->second->unit=&u;
}
void Removed(const TechnoClass& u) {
    if (flights.empty()) return;
    auto it=flights.find(u.Fetch_ID());
    if (it!=flights.end() && it->second->unit==&u) it->second->unit=nullptr;
}
void Tick(HouseClass& h) {
    auto it=active.find(&h);
    if (it==active.end()) return;
    const auto* p=service();
    if (!p) return;
    auto& orders=it->second;
    for (auto pos=orders.begin();pos!=orders.end();) {
        auto& trip=(pos++)->second;
        if (Job::tick(trip,*p)) continue;
        bool last=orders.size()==1;
        delete trip.order; // destructor unlinks from both indexes
        if (last) return;
    }
}
bool Full(HouseClass& h,const TechnoTypeClass& t) {
    YR_CorePlanV1 cfg{};
    if (!plan(h,t,cfg) || !cfg.max_active || !carrier(cfg)) return false;
    int remaining=cfg.max_active;
    if (auto it=active.find(&h);it!=active.end())
        for (auto& [id,trip]:it->second) if (trip.order->Get_Object() && --remaining<=0) return true;
    // User admission only. Count both shared lanes and their waiting lists,
    // including suspended products. Resume/promotion never re-enters this check.
    FactoryClass* previous=nullptr;
    for (int cat:{0,5}) {
        auto* f=h.Fetch_Factory(RTTI_BUILDINGTYPE,false,cat);
        if (!f || f==previous) continue;
        previous=f;
        if (f->Get_Object() && Fabricating(*f) && --remaining<=0) return true;
        for (int i=0;auto* type=YR::Common::Production::Engine::Orders::Queued(*f,i);++i)
            if (plan(h,*type,cfg) && --remaining<=0) return true;
    }
    return false;
}
}
