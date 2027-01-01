// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "globals.h"
#include "type_updates.h"
#include "economic_visual_api.h"
#include "yrpp_a_spawn.h"
#include "unit_hull.h"
#include "yrpp_a_loss.h"
#include "yrpp_a_guard.h"
#include "yrpp_b_native.h"
#include "simulation_bridge.h"
#include "rules_session.h"
#include "techno_ref.h"
#include "unit_spawn.h"
#include "game/ares_conversion.h"
#include "game/common_orders.h"
#include "game/production_index.h"
#include "factory.h"
#include "core_delivery.h"
#include "overtype.h"
#include <memory>
#include "game/common_space.h"
#include "game/ecs/spatial.h"
#include "game/engine_lifetime.h"
#include "aircraft.h"
#include "airctype.h"
#include "infantry.h"
#include "infatype.h"
#include "unit.h"
#include "unittype.h"
#include "building.h"
#include "builtype.h"
#include "terrain.h"
#include "terrtype.h"
#include "_map.h"
#include "mouse.h"
#include "drive.h"
#include "ship.h"
#include "scenario.h"
#include "team.h"
#include "yrpp_a_claims.h"
#include "yrpp_a_refs.h"
#include "garrison_runtime.h"
#include "unit_runtime.h"
#include "game/ares_defence.h"
#include "game/ares_income.h"
#include "inline.h"
#include "counter_runtime.h"
#include "techno_policy.h"
#include "house.h"
#include "tiberium.h"
#include "_rules.h"
#include "rules.h"
#include "voc.h"
#include "game/engine_combat.h"
#include "game/ecs/ammunition.h"
#include "parasite.h"
#include "session.h"
#include <cmath>
#include <algorithm>

// There is no predecessor index. Walk only to the named seat, once per
// committed removal or placement attempt. Never follow a link past count.
static bool FindSeat(const CargoClass& cargo,FootClass& rider,FootClass*& prev) {
    auto* item=cargo.Attached_Object();
    for (int left=cargo.How_Many();left>0 && item;--left) {
        if (item==&rider) return left==1 ? !item->Next :
            item->Next && item->Next!=item && item->Next->Is_Foot();
        prev=item;
        item=item->Next && item->Next->Is_Foot() ? static_cast<FootClass*>(item->Next) : nullptr;
    }
    return false;
}

// Valuation is optional and only runs for a requested removal. No cached
// aggregate can encode independent per-type rounding or current owner costs.
static bool SeatValue(const TechnoClass& host,FootClass& rider,FootClass* parasite,double factor,int& total) {
    if (!factor) return true;
    const int mask=GameExtensions::Battle::UnitRule(YR_B_RULE_SEAT_VALUE,host,&rider,15,0,15);
    auto add=[&](const TechnoTypeClass* type,HouseClass* owner,int bit) {
        if (!type || !owner) return false;
        if (!(mask&bit)) return true;
        const double amount=type->GetRefund(owner,true)*factor;
        if (!std::isfinite(amount) || amount<0 || amount>INT_MAX) return false;
        const int part=static_cast<int>(amount);
        if (part>INT_MAX-total) return false;
        total+=part;
        return true;
    };
    if (!add(rider.Techno_Type_Class(),rider.House,1)) return false;
    auto* child=rider.Cargo.Attached_Object();
    for (int left=rider.Cargo.How_Many();left>0;--left) {
        if (!child || child==&rider || !child->IsActive || child->DestructionSettled ||
            !add(child->Techno_Type_Class(),child->House,2)) return false;
        if (child->Next && !child->Next->Is_Foot()) return false;
        child=static_cast<FootClass*>(child->Next);
    }
    if (child || (parasite && !add(parasite->Techno_Type_Class(),parasite->House,4))) return false;
    const int thief=rider.EnteredByInfType;
    return thief==INFANTRY_NONE || (thief>=0 && thief<InfantryTypes.Count() && add(InfantryTypes[thief],rider.House,8));
}

bool CargoClass::ConsumeSeat(TechnoClass& host,FootClass& rider,bool credit,double factor,int suppression,int* refundValue) {
    using YR::Common::Combat::Engine::Identity;
    if (refundValue) *refundValue=0;
    if (this!=&host.Cargo || !rider.IsInLimbo || &host==&rider ||
        !host.Techno_Type_Class() || !rider.Techno_Type_Class()) return false;
    if (host.Fetch_RTTI()==RTTI_BUILDING) {
        auto& site=static_cast<BuildingClass&>(host);
        if (site.Class->Tunnel.ID || !site.IsAbsorbAllowed() ||
            (rider.Transporter && rider.Transporter!=&host)) return false;
    } else if (!host.Is_Foot() || rider.Transporter!=&host ||
        (host.Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass&>(host).LiftedUnit==rider.Fetch_ID())) return false;
    const Identity carrier(&host),member(&rider);
    FootClass* prev=nullptr;
    if (!carrier.registration || !member.registration || !FindSeat(*this,rider,prev)) return false;
    auto* parasite=rider.ParasiteEatingMe;
    const Identity attached(parasite);
    if (parasite && (!suppression || !attached.registration || !parasite->IsActive ||
        !parasite->ParasiteImUsing || parasite->ParasiteImUsing->Victim!=&rider ||
        parasite->ParasiteImUsing->Owner!=parasite)) return false;
    int refund=0;
    if (!SeatValue(host,rider,parasite,factor,refund)) return false;
    // The provider can discount only the validated total, before unlink or credit.
    if (refund>0) refund=GameExtensions::Battle::UnitRule(
        YR_B_RULE_SEAT_QUOTE,host,&rider,refund,0,refund,refund);
    // First aboard is the tail. Its predecessor becomes gunner, never the
    // most recently boarded unit at the head of a multi-seat transport.
    const bool gunner=host.Is_Foot() && host.Techno_Type_Class()->Gunner && !rider.Next;
    const Identity replacement(gunner ? prev : nullptr);
    auto* owner=host.House;
    if (prev) prev->Next=rider.Next;
    else CargoHold=static_cast<FootClass*>(rider.Next);
    --Quantity;
    rider.Next=nullptr;
    if (rider.InOpenToppedTransport) host.ExitedOpenTopped(&rider);
    rider.Transporter=nullptr;
    rider.IsInTransport=false;
    if (refund) owner->Refund_Money(refund);
    if (refundValue) *refundValue=refund;
    RosterChanged(&rider);
    // From the splice onward, callbacks may destroy either participant.
    // A committed request must never be retried on a replacement identity.
    const auto alive=[&] { return member.Matches(&rider) && rider.IsActive && !rider.DestructionSettled; };
    const auto source=[&]() -> TechnoClass* {
        return credit && carrier.Matches(&host) && host.IsActive && host.House==owner &&
            !host.DestructionSettled ? &host : nullptr;
    };
    if (gunner && carrier.Matches(&host) && alive()) {
        auto& vehicle=static_cast<FootClass&>(host);
        vehicle.RemoveGunner(&rider);
        if (replacement.registration && carrier.Matches(&host) && replacement.Matches(prev) &&
            prev->Transporter==&host && !prev->Next && prev->IsActive && !prev->DestructionSettled)
            vehicle.ReceiveGunner(prev);
    }
    if (!alive()) return true;
    if (parasite && attached.Matches(parasite) && rider.ParasiteEatingMe==parasite &&
        parasite->ParasiteImUsing && parasite->ParasiteImUsing->Victim==&rider &&
        parasite->ParasiteImUsing->Owner==parasite) {
        parasite->ParasiteImUsing->SuppressionTimer=suppression;
        parasite->ParasiteImUsing->ExitUnit();
        if (!alive()) return true;
    }
    rider.Remove_From_Team();
    if (!alive()) return true;
    if (rider.PassengerOriginalHouse) rider.Restore_Passenger_Owner();
    if (!alive()) return true;
    if (rider.Cargo.How_Many()) rider.Kill_Cargo(source());
    if (!alive()) return true;
    YR::Common::Combat::Engine::CreditDeath(rider,source(),nullptr);
    if (member.Matches(&rider) && rider.IsActive) rider.Delete_Me();
    return true;
}

// Keep the exact splice for rollback. Roster callbacks cannot observe a
// transient detach on a failed placement.
bool CargoClass::TryUnload(FootClass& host,FootClass& rider,CellClass& cell,bool deck) {
    FootClass* prev=nullptr;
    if (!FindSeat(*this,rider,prev)) return false;
    auto* sling=host.Fetch_RTTI()==RTTI_UNIT ? static_cast<UnitClass*>(&host) : nullptr;
    const bool lifted=sling && sling->LiftedUnit==rider.Fetch_ID();
    Coord pos=cell.Center_Coord();
    if (lifted) {
        // A lifted payload lands on the deck when the cell spans a bridge
        // (old Carryall.cpp GetCoordsWithBridge landing), otherwise on the
        // ground. Dropping under a deck stays rejected.
        if ((deck && !cell.IsUnderBridge) || (!deck && cell.IsUnderBridge) ||
            cell.Cell_Building() || cell.Cell_Unit(deck) ||
            rider.Can_Enter_Cell(&cell,FACING_NONE,-1,nullptr,true)!=MOVE_OK) return false;
        pos=Coord(cell.CellID);
        pos.Z=Map.Get_Height_GL(pos);
    }
    const YR::ECS::SpatialLayer landing{bool(deck)};
    pos.Z=landing.AboveTerrain(pos.Z);
    if (rider.Fetch_RTTI()==RTTI_INFANTRY) pos=cell.Closest_Free_Spot(pos,false,deck);
    if (pos==COORD_NONE) return false;
    const bool bridge=rider.IsOnBridge;
    rider.IsOnBridge=deck;
    if (!lifted && rider.Can_Enter_Cell(&cell,FACING_NONE,landing.Level(cell.Height))!=MOVE_OK) {
        rider.IsOnBridge=bridge;
        return false;
    }
    auto* next=rider.Next;
    if (prev) prev->Next=next;
    else CargoHold=static_cast<FootClass*>(next);
    rider.Next=nullptr;
    --Quantity;
    const YR::Common::Engine::UnloadScope unloading(&rider);
    const auto facing=lifted ? host.SecondaryFacing.Current().As_Dir256() : host.PrimaryFacing.Current().As_Dir256();
    if (!rider.Unlimbo(pos,facing)) {
        rider.IsOnBridge=bridge;
        rider.Next=next;
        if (prev) prev->Next=&rider;
        else CargoHold=&rider;
        ++Quantity;
        return false;
    }
    rider.HiddenTick=TechnoClass::HiddenRole::None;
    MissionType mission=MISSION_GUARD;
    if (lifted) {
        sling->LiftedUnit=-1;
        GameExtensions::Units::ForgetPayloadIndex(host.Fetch_ID());
        const auto* cfg=GameExtensions::Units::Traits(sling->Class->Name());
        if (cfg && cfg->drop_mission[0] && !cfg->drop_mission[31]) {
            const auto selected=MissionClass::Mission_From_Name(cfg->drop_mission);
            if (selected!=MISSION_NONE) mission=selected;
        }
    }
    if (rider.InOpenToppedTransport) host.ExitedOpenTopped(&rider);
    rider.Transporter=nullptr;
    rider.IsInTransport=false;
    if (host.Techno_Type_Class()->Gunner && !prev) {
        host.RemoveGunner(&rider);
        if (CargoHold) host.ReceiveGunner(CargoHold);
    }
    rider.Assign_Destination(nullptr,true);
    rider.QueueMission(mission,false);
    RosterChanged(&rider);
    // Custom unlimbo implementations can bypass TechnoClass::Unlimbo.
    if (rider.PassengerOriginalHouse) rider.Restore_Passenger_Owner();
    return true;
}

namespace GameExtensions::Modules {
namespace {
namespace N=YR::Common;
using Ref=YR_TechnoRefV1;
using Point=YR_WorldCellV1;
using SimulationBridge::Authorized;
// Reject foreign threads before accessing any session or map state.
bool Available() noexcept {
    return N::OnSimulationThread() && (OfflineSession() || Coordinated());
}
TechnoClass* Actor(const Ref* ref,bool limbo=false) {
    const TechnoClass* ptr{};
    auto result=TechnoRefs::ResolveRef(ref,-1,ptr);
    return result==(limbo ? YR_TECHNO_LIMBO : YR_TECHNO_OK) ? const_cast<TechnoClass*>(ptr) : nullptr;
}
TechnoTypeClass* Type(YR_WorldTypeV1 t) {
    if (!N::Scenario().Accepts(t.generation) || t.index<0) return nullptr;
    switch (t.kind) {
    case YR_TECHNO_INFANTRY: return t.index<InfantryTypes.Count()?InfantryTypes[t.index]:nullptr;
    case YR_TECHNO_UNIT: return t.index<UnitTypes.Count()?UnitTypes[t.index]:nullptr;
    case YR_TECHNO_AIRCRAFT: return t.index<AircraftTypes.Count()?AircraftTypes[t.index]:nullptr;
    case YR_TECHNO_BUILDING: return t.index<BuildingTypes.Count()?BuildingTypes[t.index]:nullptr;
    default: return nullptr;
    }
}
CellClass* Tile(Point p) {
    if (unsigned(p.x)>=MAP_CELL_W || unsigned(p.y)>=MAP_CELL_H || unsigned(p.layer)>1) return nullptr;
    const Cell cell(p.x,p.y);
    auto* tile=const_cast<CellClass*>(N::Space::Lookup(Map,cell));
    return tile && Map.In_Radar(cell) && (!p.layer || tile->IsUnderBridge) ? tile : nullptr;
}
int32_t __cdecl Occupancy(uint64_t generation,Point p,YR_OccupancyV1* out) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    auto* cell=Tile(p);
    if (!out || !cell) return YR_SIM_BAD_ARGUMENT;
    // Native occupation is maintained on placement, removal and reload.
    // Walk the requested layer once, including non-anchor foundation cells.
    YR_OccupancyV1 result{{},-1,-1,cell->IsUnderBridge ? (cell->IsBridgeTraversable ? 2:1):0,cell->Height};
    unsigned count=0;
    for (auto* o=cell->Cell_Occupier(p.layer!=0);o;o=o->Next) {
        if (++count>YR_CELL_LIMIT) return YR_CELL_OVERFLOW;
        if (!o->IsActive || o->IsInLimbo) continue;
        if (o->Fetch_RTTI()==RTTI_BUILDING) {
            auto& b=*static_cast<BuildingClass*>(o);
            if (b.Strength<=0 || b.DestructionSettled) continue;
            result.building=TechnoRefs::Make(b);
            if (!result.building.registration) return YR_SIM_EXPIRED;
        } else if (o->Fetch_RTTI()==RTTI_TERRAIN) {
            const auto* terrain=static_cast<TerrainClass*>(o);
            if (!terrain->Class) return YR_SIM_EXPIRED;
            result.terrain_id=o->Fetch_ID();
            result.terrain_type=terrain->Class->Fetch_Heap_ID();
        }
    }
    *out=result;
    return 1;
}
const ObjectTypeClass* ShapeType(YR_WorldTypeV1 type) {
    if (type.index<0) return nullptr;
    if (type.kind==YR_TECHNO_BUILDING) return Type(type);
    if (type.kind==YR_FOOTPRINT_TERRAIN && type.index<TerrainTypes.Count()) return TerrainTypes[type.index];
    return nullptr;
}
int32_t __cdecl OverlapsRect(const YR_FootprintRectV1* q,int32_t* out) {
    if (!q || q->struct_size<sizeof(*q) || !out) return YR_SIM_BAD_ARGUMENT;
    if (!Available() || !N::Scenario().Accepts(q->type.generation)) return YR_SIM_DENIED;
    if (q->spacing>16 || q->include_bib>1 || (q->include_bib && q->type.kind!=YR_TECHNO_BUILDING) ||
        unsigned(q->anchor_x)>=MAP_CELL_W || unsigned(q->anchor_y)>=MAP_CELL_H ||
        unsigned(q->x)>=MAP_CELL_W || unsigned(q->y)>=MAP_CELL_H ||
        q->width<=0 || q->height<=0 || q->width>MAP_CELL_W-q->x || q->height>MAP_CELL_H-q->y)
        return YR_SIM_BAD_ARGUMENT;
    if (q->type.kind==YR_TECHNO_UNIT) {
        const auto cells=Hull::Shape(Type(q->type),0);
        if (cells.empty()) return YR_SIM_BAD_ARGUMENT;
        *out=0;
        for (const auto& p:cells) {
            const int x=q->anchor_x+p.X-q->x,y=q->anchor_y+p.Y-q->y,gap=int(q->spacing);
            if (x>=-gap && x<q->width+gap && y>=-gap && y<q->height+gap) { *out=1; break; }
        }
        return 1;
    }
    const auto* shape=ShapeType(q->type);
    if (!shape) return YR_SIM_BAD_ARGUMENT;
    const auto* list=shape->Occupy_List(false);
    if (!list || *list==REFRESH_EOL) return YR_SIM_REJECTED;
    // Expand the request, not the footprint. Only actual cells are tested,
    // without a second list, rasterization or a cache of candidate positions.
    const int gap=int(q->spacing);
    const int left=q->x-q->anchor_x-gap, top=q->y-q->anchor_y-gap;
    const int right=left+q->width+gap*2, bottom=top+q->height+gap*2;
    if (q->include_bib) {
        const auto* building=static_cast<const BuildingTypeClass*>(shape);
        const int h=building->Height(false);
        if (building->Height(true)>h && h<bottom && h>=top && left<building->Width() && right>0) {
            *out=1;
            return 1;
        }
    }
    for (auto* p=list;*p!=REFRESH_EOL;++p) {
        if (p->X>=left && p->X<right && p->Y>=top && p->Y<bottom) {
            *out=1;
            return 1;
        }
    }
    *out=0;
    return 1;
}
int32_t __cdecl Footprint(YR_WorldTypeV1 type,YR_OffsetV1* out,uint32_t capacity) {
    if (!Available() || !N::Scenario().Accepts(type.generation)) return YR_SIM_DENIED;
    if (!out || !capacity || type.index<0) return YR_SIM_BAD_ARGUMENT;
    if (type.kind==YR_TECHNO_UNIT) {
        const auto cells=Hull::Shape(Type(type),0);
        if (cells.empty()) return YR_SIM_BAD_ARGUMENT;
        if (cells.size()>capacity) return YR_CELL_OVERFLOW;
        uint32_t n=0;
        for (const auto& p:cells) out[n++]={p.X,p.Y};
        return int32_t(n);
    }
    const auto* t=ShapeType(type);
    if (!t) return YR_SIM_BAD_ARGUMENT;
    auto* list=t->Occupy_List(false);
    if (!list) return YR_SIM_REJECTED;
    // One requested shape, not its bounding rectangle. The native list is
    // sentinel terminated so offsets cannot be copied by a known count.
    uint32_t n=0;
    for (;*list!=REFRESH_EOL;++list) {
        if (n>=capacity || n>=MAP_CELL_W*MAP_CELL_H) return YR_CELL_OVERFLOW;
        out[n++]={list->X,list->Y};
    }
    return n ? int32_t(n) : YR_SIM_REJECTED;
}
int32_t __cdecl Garrison(const Ref* host,int32_t index,YR_ManifestV1* out) {
    if (!out || index< -1 || !host || host->kind!=YR_TECHNO_BUILDING) return YR_SIM_BAD_ARGUMENT;
    if (!Available()) return YR_SIM_DENIED;
    auto* h=static_cast<BuildingClass*>(Actor(host));
    if (!h) return YR_SIM_EXPIRED;
    if (index>=h->Occupants.Count()) return YR_SIM_BAD_ARGUMENT;
    YR_ManifestV1 value{uint32_t(h->Occupants.Count()),uint32_t(h->Class->MaxNumberOccupants)};
    if (index>=0) {
        const auto* item=h->Occupants[index];
        if (!item || !item->IsActive || item->Strength<=0 || item->DestructionSettled ||
            !(value.member=TechnoRefs::Make(*item)).registration) return YR_SIM_EXPIRED;
    }
    *out=value;
    return 1;
}
int32_t __cdecl ReleaseBoarding(uint64_t token,const Ref* carrier,const Ref* member) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!carrier || carrier->kind!=YR_TECHNO_UNIT) return YR_SIM_BAD_ARGUMENT;
    auto* h=static_cast<UnitClass*>(Actor(carrier));
    auto* r=Actor(member);
    if (!h || !r) return YR_SIM_EXPIRED;
    if (h->BoardingRider!=r->Fetch_ID()) return YR_SIM_REJECTED;
    h->BoardingRider=-1;
    return 1;
}
int32_t __cdecl Manifest(const Ref* host,int32_t index,YR_ManifestV1* out) {
    if (!out || index< -1) return YR_SIM_BAD_ARGUMENT;
    if (!Available()) return YR_SIM_DENIED;
    auto* h=Actor(host);
    if (!h) return YR_SIM_EXPIRED;
    const int n=h->Cargo.How_Many();
    if (index>=n) return YR_SIM_BAD_ARGUMENT;
    YR_ManifestV1 value{uint32_t(n),uint32_t(h->Techno_Type_Class()->MaxPassengers)};
    if (index>=0) {
        auto* item=h->Cargo.Attached_Object();
        // No reverse seat index exists. Bound lookup to this one native hold.
        while (index-- && item) item=item->Next && item->Next->Is_Foot() ? static_cast<FootClass*>(item->Next):nullptr;
        if (!item || !item->IsActive || item->Strength<=0 || item->DestructionSettled ||
            !(value.member=TechnoRefs::Make(*item)).registration) return YR_SIM_EXPIRED;
    }
    *out=value;
    return 1;
}
bool Nearby(const TechnoClass& host,int x,int y) {
    return std::abs(int(host.PositionCell.X)-x)<=1 && std::abs(int(host.PositionCell.Y)-y)<=1;
}
// RADIO_CAN_LOAD dispatches native code. Re-resolve both endpoints before
// touching either of them again, even for transfers between current allies.
int32_t CheckBoardingRadio(const Ref* carrier,const Ref* member,TechnoClass* h,TechnoClass* r) {
    auto* const hostOwner=h->House;
    auto* const riderOwner=r->House;
    const auto answer=r->Transmit_Message(RADIO_CAN_LOAD,h);
    if (Actor(carrier)!=h || Actor(member)!=r || h->House!=hostOwner || r->House!=riderOwner)
        return YR_SIM_EXPIRED;
    if (answer!=RADIO_ROGER || r->Transporter || r->IsInTransport || r->IsTethered ||
        !hostOwner->Is_Ally(r) || !riderOwner->Is_Ally(h)) return YR_SIM_REJECTED;
    return 1;
}
bool WithinBoardDistance(const TechnoClass& host,const TechnoClass& rider,int distance) {
    const Coord a=host.PositionCoord,b=rider.PositionCoord;
    return std::abs(int64_t(a.X)-b.X)<distance && std::abs(int64_t(a.Y)-b.Y)<distance &&
        std::abs(int64_t(a.Z)-b.Z)<LEVEL_LEPTON_H;
}
bool FastBoardReady(UnitClass& host,FootClass& rider,int distance) {
    return host.Class && !host.IsOnBridge && !rider.IsOnBridge && !host.In_Air() && !rider.In_Air() &&
        !host.IsBeingWarpedOut() && !host.IsDeactivated() && host.LiftRequest<0 &&
        (host.BoardingRider<0 || host.BoardingRider==rider.Fetch_ID()) &&
        (rider.CurrentMission==MISSION_ENTER || (rider.QueueUpToEnter==&host &&
            (rider.CurrentMission==MISSION_MOVE || rider.CurrentMission==MISSION_GUARD))) &&
        rider.MissionQueue==MISSION_NONE &&
        !rider.Is_Immobilized() && !rider.IsMindControlled() &&
        (rider.Fetch_RTTI()!=RTTI_UNIT || !static_cast<UnitClass&>(rider).IsDeactivated()) &&
        WithinBoardDistance(host,rider,distance);
}
bool LeavesDockRoom(UnitClass& host,FootClass& rider,int distance) {
    auto* first=host.RadioLinkCount() ? host.FUN_0065AD30(0) : nullptr;
    if (!first || first==&rider || !first->Is_Foot() || static_cast<FootClass*>(first)->NavCom!=&host ||
        !WithinBoardDistance(host,*first,distance)) return true;
    const auto& type=*host.Class;
    if (!type.PassengersBySize) return Units::CabinLoad(host,false)<type.MaxPassengers-1;
    // Only for a competing nearby radio link after successful admission.
    // The native hold has no cached size. Use its exact per-seat rounding.
    return Units::CabinLoad(host,true)+rider.Techno_Type_Class()->Size+
        first->Techno_Type_Class()->Size<=type.MaxPassengers;
}
int32_t BoardChecked(const Ref* carrier,const Ref* member,int distance) {
    auto* h=Actor(carrier);
    auto* r=Actor(member);
    if (!h || !r) return YR_SIM_EXPIRED;
    if (h==r || !h->House || !r->House || (carrier->kind!=YR_TECHNO_UNIT && carrier->kind!=YR_TECHNO_AIRCRAFT) ||
        (member->kind!=YR_TECHNO_INFANTRY && member->kind!=YR_TECHNO_UNIT) || r->Transporter ||
        r->IsInTransport || r->IsTethered || r->In_Air() || h->In_Air() || r->IsOnBridge!=h->IsOnBridge ||
        (!distance && !Nearby(*h,r->PositionCell.X,r->PositionCell.Y)) ||
        !h->Get_Cell_Ptr()) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    auto& rider=*static_cast<FootClass*>(r);
    auto* unit=carrier->kind==YR_TECHNO_UNIT ? static_cast<UnitClass*>(h) : nullptr;
    if (!h->House->Is_Ally(r) || !r->House->Is_Ally(h) ||
        (unit && (unit->IsDeactivated() || unit->LiftRequest>=0 ||
            (unit->BoardingRider>=0 && unit->BoardingRider!=r->Fetch_ID())))) return YR_SIM_REJECTED;
    // A fast ENTER is valid for this pair, their types and the order that
    // asked for admission. Radio is virtual and may replace any of them.
    if (distance && !unit) return YR_SIM_REJECTED;
    const auto* hostType=distance ? unit->Class : nullptr;
    const auto* riderType=distance ? rider.Techno_Type_Class() : nullptr;
    const auto* nav=distance ? rider.NavCom : nullptr;
    const auto* archive=distance ? rider.ArchiveTarget : nullptr;
    TechnoClass* const waiting=distance ? rider.QueueUpToEnter : nullptr;
    const auto* link=distance && rider.RadioLinkCount() ? rider.FUN_0065AD30(0) : nullptr;
    const auto status=CheckBoardingRadio(carrier,member,h,r);
    if (status==YR_SIM_EXPIRED) return status;
    if (distance && (unit->Class!=hostType || rider.Techno_Type_Class()!=riderType ||
        rider.NavCom!=nav || rider.ArchiveTarget!=archive || rider.QueueUpToEnter!=waiting ||
        (rider.RadioLinkCount() ? rider.FUN_0065AD30(0) : nullptr)!=link))
        return YR_SIM_EXPIRED;
    if (status!=1) return status;
    if (distance && (!FastBoardReady(*unit,rider,distance) ||
        FastBoardDistance(*unit->Class)!=distance || !LeavesDockRoom(*unit,rider,distance))) return YR_SIM_REJECTED;
    if (!YR::Game::PassengerLimbo::Enter(rider)) return YR_SIM_REJECTED;
    if (unit) unit->BoardingRider=-1;
    rider.QueueUpToEnter=nullptr;
    rider.ArchiveTarget=nullptr;
    rider.IsOnBridge=false;
    rider.MissionAccumulateTime=0;
    rider.sub_70DE00(0);
    rider.SetCurrentWeaponStage(0);
    rider.Transporter=h;
    rider.IsInTransport=true;
    h->AddPassenger(&rider);
    if (Actor(carrier)!=h || Actor(member,true)!=r) return YR_SIM_EXPIRED;
    if (h->Techno_Type_Class()->OpenTopped) h->EnteredOpenTopped(&rider);
    if (rider.Techno_Type_Class()->OpenTopped) rider.SetTargetForPassengers(nullptr);
    rider.Hidden();
    return 1;
}
int32_t __cdecl Board(uint64_t token,const Ref* carrier,const Ref* member) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    return BoardChecked(carrier,member,0);
}
int32_t __cdecl Unload(uint64_t token,const Ref* carrier,const Ref* member,Point p) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    auto* h=Actor(carrier);
    auto* r=Actor(member,true);
    if (!h || !r) return YR_SIM_EXPIRED;
    auto* cell=Tile(p);
    if (!cell || !h->Is_Foot() || !r->Is_Foot() || r->Transporter!=h || h->In_Air() ||
        !Nearby(*h,p.x,p.y) || bool(p.layer)!=h->IsOnBridge || (p.layer && !cell->IsBridgeTraversable) ||
        (carrier->kind==YR_TECHNO_UNIT && static_cast<UnitClass*>(h)->LiftedUnit==r->Fetch_ID()))
        return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    return h->Cargo.TryUnload(*static_cast<FootClass*>(h),*static_cast<FootClass*>(r),*cell,p.layer!=0)
        ? 1 : YR_SIM_REJECTED;
}
int32_t __cdecl Convert(uint64_t token,const Ref* subject,YR_WorldTypeV1 type,Ref* out) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!out || !subject || subject->kind!=type.kind) return YR_SIM_BAD_ARGUMENT;
    auto* actor=Actor(subject);
    auto* target=Type(type);
    if (!actor || !target) return YR_SIM_EXPIRED;
    ReadOnlyScope guard;
    if (!Convert_Actor_Type(*actor,*target)) return YR_SIM_REJECTED;
    if (Actor(subject)!=actor) return YR_SIM_EXPIRED;
    *out=TechnoRefs::Make(*actor);
    return 1;
}
bool LegalSite(const BuildingTypeClass* site,HouseClass* h,Point p,const CellClass* tile,bool wreck=false) {
    // A placement command can name a border cell even for place-anywhere
    // types. Native legality can skip map bounds, so check the exact
    // foundation once before any map indexing, allocation or side effect.
    auto* offset=site->Occupy_List(true);
    if (!offset || *offset==REFRESH_EOL) return false;
    for (;*offset!=REFRESH_EOL;++offset) {
        if (!Tile({p.x+offset->X,p.y+offset->Y,0})) return false;
    }
    return wreck || site->Legal_Placement(tile->CellID,h);
}
int32_t PlaceChecked(const YR_PlacementV1* request,Ref* out,bool animation=false,bool wreck=false) {
    if (!request || request->struct_size<sizeof(*request)) return YR_SIM_BAD_ARGUMENT;
    const auto [size,facing,type,owner,p,dx,dy,hp]=*request;
    if (dx< -128 || dx>127 || dy< -128 || dy>127 || (!wreck && hp<0)) return YR_SIM_BAD_ARGUMENT;
    const bool roll=animation && facing==YR_ANIM_RANDOM_FACING;
    if (!out || (!roll && facing>255) || unsigned(owner.slot)>=unsigned(Houses.Count())) return YR_SIM_BAD_ARGUMENT;
    auto* t=Type(type);
    auto* h=Houses[owner.slot];
    if (!t || owner.generation!=type.generation || !h || h->Fetch_ID()!=owner.id || h->IsDefeated) return YR_SIM_EXPIRED;
    auto* tile=Tile(p);
    if (!tile || (p.layer && !tile->IsBridgeTraversable)) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    if (!wreck && hp && hp>t->MaxStrength) return YR_SIM_BAD_ARGUMENT;
    bool consumed=false;
    if (type.kind==YR_TECHNO_BUILDING) {
        const auto* site=static_cast<BuildingTypeClass*>(t);
        consumed=site->IsWall || site->PowersUpBuilding[0] || Units::Universal(site->Name());
        if (site->IsWall && !site->ToOverlay) return YR_SIM_REJECTED;
        // These paths consume the building and commit an overlay/upgrade.
        // They cannot satisfy the contract of returning a new live actor.
        if (dx || dy || p.layer || (!wreck && (consumed || site->IsFirestormWall ||
            (site->ToOverlay && site->ToOverlay->IsWall)))) return YR_SIM_REJECTED;
        if (!LegalSite(site,h,p,tile,wreck)) return YR_SIM_REJECTED;
    }
    Coord pos=tile->Center_Coord();
    pos.X+=dx;
    pos.Y+=dy;
    if (p.layer) pos.Z+=BRIDGE_CELL_HEIGHT*LEVEL_LEPTON_H;
    if (!wreck && type.kind==YR_TECHNO_INFANTRY) pos=tile->Closest_Free_Spot(pos,false,p.layer!=0);
    if (pos==COORD_NONE) return YR_SIM_REJECTED;
    auto* obj=static_cast<TechnoClass*>(t->Create_One_Of(h));
    if (!obj) return YR_SIM_REJECTED;
    if (obj->House!=h || obj->Techno_Type_Class()!=t || !obj->IsInLimbo) {
        obj->Delete_Me();
        return YR_SIM_REJECTED;
    }
    if (wreck || hp) obj->Strength=obj->EstimatedHealth=hp;
    obj->IsOnBridge=p.layer;
    const auto ref=TechnoRefs::Make(*obj);
    if (!ref.registration || (!wreck && obj->Is_Foot() &&
        obj->Can_Enter_Cell(tile,FACING_NONE,tile->Height+(p.layer?BRIDGE_CELL_HEIGHT:0))!=MOVE_OK)) {
        obj->Delete_Me();
        return YR_SIM_REJECTED;
    }
    obj->QueueMission(MISSION_GUARD,false);
    // Only the authorized animation path can draw, once, after validation
    // and occupancy checks. Normal place/spawn and wrecks require a facing.
    const auto direction=roll ? Random_Pick(0,255) : int(facing);
    // Native wrecks follow Mix's forced placement after their source leaves.
    // Keep foundation bounds, supported object kinds and reference validation.
    struct WreckPlacementScope {
        bool active;
        explicit WreckPlacementScope(bool value):active(value) {if (active) ++ScenarioInit;}
        ~WreckPlacementScope() {if (active) --ScenarioInit;}
    };
    const YR::Common::Combat::Engine::Identity identity(obj);
    bool placed=false;
    {WreckPlacementScope force(wreck);placed=obj->Unlimbo(pos,static_cast<Dir256>(direction));}
    // Native walls/upgrades consume their temporary actor. A committed result
    // has no techno reference and must never receive pose/locomotor operations.
    if (wreck && !identity.Matches(obj)) return placed && consumed ? 1 : YR_SIM_REJECTED;
    if (!wreck && Actor(&ref)!=obj) {
        if (Actor(&ref,true)==obj) obj->Delete_Me();
        return placed ? YR_SIM_EXPIRED : YR_SIM_REJECTED;
    }
    if (!placed || obj->House!=h || obj->Techno_Type_Class()!=t || bool(obj->IsOnBridge)!=bool(p.layer)) {
        obj->Delete_Me();
        return YR_SIM_REJECTED;
    }
    *out=ref;
    return 1;
}
int32_t __cdecl Place(uint64_t token,const YR_PlacementV1* request,Ref* out) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    return PlaceChecked(request,out);
}
int32_t __cdecl Spawn(uint64_t token,YR_WorldTypeV1 type,YR_WorldHouseV1 owner,Point p,uint32_t facing,Ref* out) {
    const YR_PlacementV1 req{sizeof(req),facing,type,owner,p};
    return Place(token,&req,out);
}
int32_t __cdecl Order(uint64_t token,const YR_WorldOrderV1* req) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!req || req->struct_size<sizeof(*req)) return YR_SIM_BAD_ARGUMENT;
    const auto& r=*req;
    auto* actor=Actor(&r.subject);
    if (!actor || !actor->House || actor->House->Fetch_ID()!=r.expected_owner ||
        actor->Techno_Type_Class()->Fetch_Heap_ID()!=r.expected_type) return YR_SIM_EXPIRED;
    if (!actor->Is_Foot() || !N::Orders::CanOrder(*actor)) return YR_SIM_REJECTED;
    auto& foot=*static_cast<FootClass*>(actor);
    ReadOnlyScope guard;
    MissionType mission=MISSION_GUARD;
    CellClass* dest=nullptr;
    TechnoClass* target=nullptr;
    switch (r.action) {
    case YR_ORDER_MOVE:
        if (foot.Movement_Blocked(true)) return YR_SIM_REJECTED;
        dest=Tile(r.cell);
        if (!dest || (r.cell.layer && !dest->IsBridgeTraversable)) return YR_SIM_REJECTED;
        mission=MISSION_MOVE;
        break;
    case YR_ORDER_ATTACK:
        target=Actor(&r.target);
        if (!target || target==actor) return YR_SIM_REJECTED;
        mission=MISSION_ATTACK;
        break;
    case YR_ORDER_DEPLOY:
        if (!actor->Can_Deploy_Now() || actor->Manual_Unload_Blocked()) return YR_SIM_REJECTED;
        mission=MISSION_UNLOAD;
        break;
    case YR_ORDER_STOP: case YR_ORDER_GUARD: break;
    default: return YR_SIM_BAD_ARGUMENT;
    }
    if (!N::Orders::Accepts(foot,mission)) return YR_SIM_REJECTED;
    foot.QueueMission(mission,false);
    if (Actor(&r.subject)!=actor) return YR_SIM_EXPIRED;
    if (foot.MissionQueue!=mission && foot.CurrentMission!=mission) return YR_SIM_REJECTED;
    if (r.action==YR_ORDER_STOP) {
        // A cancelled waypoint cannot trigger a later deployment on arrival.
        if (r.subject.kind==YR_TECHNO_UNIT) {
            auto& unit=static_cast<UnitClass&>(foot);
            unit.AutoDeployCell=0;
            unit.DeploySiteOnly=0;
        } else if (r.subject.kind==YR_TECHNO_INFANTRY) {
            static_cast<InfantryClass&>(foot).AutoDeployCell=0;
        }
        foot.AbortMotion();
        if (Actor(&r.subject)!=actor) return YR_SIM_EXPIRED;
    }
    if (target || dest || r.action==YR_ORDER_STOP) {
        foot.Assign_Target(target);
        if (Actor(&r.subject)!=actor) return YR_SIM_EXPIRED;
    }
    if (dest || r.action==YR_ORDER_STOP) {
        foot.Assign_Destination(dest,true);
        if (Actor(&r.subject)!=actor) return YR_SIM_EXPIRED;
    }
    return YR_SIM_QUEUED;
}
static_assert(MAP_CELL_W==ClaimCells::Pitch && MAP_CELL_H==ClaimCells::Pitch);
uint32_t Key(Point p) noexcept { return ClaimCells::Encode(p); }
int32_t __cdecl Mobile(uint64_t generation,int32_t slot,YR_MobileSlotV1* out) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!out || out->struct_size<sizeof(*out) || slot< -1) return YR_SIM_BAD_ARGUMENT;
    // Feet is maintained by native construction/destruction and restored by
    // LoadTechnoOrder. Keep gaps observable so a client can budget exact slots.
    YR_MobileSlotV1 row{sizeof(row),0,Feet.Count(),-1,-1};
    auto* f=slot>=0 && slot<row.total ? Feet[slot] : nullptr;
    if (f && f->IsActive && !f->IsInLimbo && f->Strength>0 && !f->DestructionSettled && f->TClass && f->House) {
        row.object=TechnoRefs::Make(*f);
        if (!row.object.registration) return YR_SIM_EXPIRED;
        row.owner={generation,f->House->Fetch_Heap_ID(),f->House->Fetch_ID()};
        const auto& t=*f->TClass;
        row.type=t.Fetch_Heap_ID();
        const auto p=f->Get_Coord();
        row.x=p.X; row.y=p.Y; row.z=p.Z;
        row.mission=int(f->CurrentMission);
        row.queued=int(f->MissionQueue);
        if (f->Team) {
            row.team=f->Team->Fetch_ID();
            if (row.team<=0) return YR_SIM_EXPIRED;
            row.flags|=YR_MOBILE_TEAM;
        }
        if (f->TarCom) {
            row.flags|=YR_MOBILE_HAS_TARGET;
            if (f->TarCom->Is_Techno()) row.target=TechnoRefs::Make(*static_cast<TechnoClass*>(f->TarCom));
        }
        if (f->NavCom) row.flags|=YR_MOBILE_HAS_DESTINATION;
        if (f->Transporter) row.flags|=YR_MOBILE_TRANSPORTED;
        if (f->BunkerLinkedItem) row.flags|=YR_MOBILE_BUNKER;
        if (f->SlaveOwner) row.flags|=YR_MOBILE_SLAVE;
        if (f->ShouldEnterAbsorber) row.flags|=YR_MOBILE_ENTER_ABSORBER;
        if (f->ShouldEnterOccupiable) row.flags|=YR_MOBILE_ENTER_OCCUPIABLE;
        if (f->ShouldGarrisonStructure) row.flags|=YR_MOBILE_GARRISON;
        if (f->Deactivated) row.flags|=YR_MOBILE_DEACTIVATED;
        if (f->IsBeingWarpedOut()) row.flags|=YR_MOBILE_WARPING_OUT;
        if (f->SpawnOwner) row.flags|=YR_MOBILE_SPAWN_OWNER;
        if (f->IsInitiated) row.flags|=YR_MOBILE_INITIATED;
        if (f->Is_Recruitable(f->House)) row.flags|=YR_MOBILE_RECRUITABLE;
        if (t.ResourceGatherer) row.flags|=YR_MOBILE_GATHERER;
        if (t.Spawned) row.flags|=YR_MOBILE_SPAWNED;
        if (t.MissileSpawn) row.flags|=YR_MOBILE_MISSILE;
        if (t.Naval) row.flags|=YR_MOBILE_NAVAL;
        if (row.object.kind==YR_TECHNO_UNIT) {
            const auto& unit=static_cast<const UnitTypeClass&>(t);
            if (unit.Harvester) row.flags|=YR_MOBILE_HARVESTER;
            if (unit.Weeder) row.flags|=YR_MOBILE_WEEDER;
        }
    }
    *out=row;
    return 1;
}
int32_t __cdecl Range(uint64_t generation,Point at,uint32_t radius,YR_SpatialHitV1* hits,uint32_t capacity) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!hits || !capacity || radius>YR_SPACE_RADIUS || !Tile(at)) return YR_SIM_BAD_ARGUMENT;
    // Only queried native lists. Deduplicate multi-cell sites via a bounded
    // stack hash table. No global index refresh or allocation per query.
    int visited[1024]{};
    int count=0;
    const int r=int(radius);
    for (int x=-r;x<=r;++x) for (int y=-r;y<=r;++y) {
        if (x*x+y*y>r*r) continue;
        Point p{at.x+x,at.y+y,at.layer};
        auto* cell=Tile(p);
        if (!cell) continue;
        unsigned n=0;
        auto* extra=Hull::At(cell->CellID,p.layer!=0,true);
        for (ObjectClass* o=extra ? extra : cell->Cell_Occupier(p.layer!=0);o;
             o=o==extra ? cell->Cell_Occupier(p.layer!=0) : o->Next) {
            if (++n>YR_CELL_LIMIT) return YR_CELL_OVERFLOW;
            if (!o->Is_Techno() || !o->IsActive || o->IsInLimbo || o->Strength<=0) continue;
            const auto& t=*static_cast<const TechnoClass*>(o);
            if (!t.House || t.DestructionSettled) continue;
            const int id=t.Fetch_ID();
            if (id<=0) return YR_SIM_EXPIRED;
            unsigned h=(unsigned(id)*2654435761u)>>22;
            while (visited[h] && visited[h]!=id) h=(h+1)&1023;
            if (visited[h]) continue;
            if (unsigned(count)>=capacity || count==512) return YR_CELL_OVERFLOW;
            visited[h]=id;
            const auto ref=TechnoRefs::Make(t);
            if (!ref.registration) return YR_SIM_EXPIRED;
            hits[count++]={ref,p,t.House->Fetch_ID()};
        }
    }
    return count;
}
int32_t __cdecl Bridge(uint64_t generation,Point p,uint32_t distance,int32_t start,YR_BridgeV1* out) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!out || out->struct_size<sizeof(*out) || p.layer || distance>YR_SPACE_RADIUS ||
        start<0 || !Tile(p)) return YR_SIM_BAD_ARGUMENT;
    const int index=Map.Zone_Connection_Index(Cell(p.x,p.y),int(distance),start);
    YR_BridgeV1 value{sizeof(value),index};
    if (index>=0) {
        const auto& c=Map.ZoneConnections[index];
        value={sizeof(value),index,c.From.X,c.From.Y,c.To.X,c.To.Y,int(c.IsPassable)};
    }
    *out=value;
    return 1;
}
int32_t __cdecl AirRange(uint64_t generation,Point at,uint32_t radius,YR_SpatialHitV1* hits,uint32_t capacity) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!hits || !capacity || at.layer || radius>YR_SPACE_RADIUS || !Tile(at)) return YR_SIM_BAD_ARGUMENT;
    // Native Add/Update maintains one bin per aircraft. Query doesn't borrow
    // CurrentVector: a nested sight callback may already be consuming it.
    const int r=int(radius);
    const int lo=AircraftTracker.GetVectorIndex(Cell(at.x-r,at.y-r));
    const int hi=AircraftTracker.GetVectorIndex(Cell(at.x+r,at.y+r));
    uint32_t count=0;
    for (int y=lo/20;y<=hi/20;++y) for (int x=lo%20;x<=hi%20;++x) {
        const auto& bin=AircraftTracker.TrackerVectors[x+y*20];
        for (int i=0;i<bin.Count();++i) {
            auto* t=bin[i];
            if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0 || !t->House ||
                t->DestructionSettled || !t->Is_Foot() || !t->In_Air()) continue;
            const Cell p=t->Get_Cell();
            const int dx=p.X-at.x,dy=p.Y-at.y;
            if (dx< -r || dx>r || dy< -r || dy>r || dx*dx+dy*dy>r*r) continue;
            if (count==capacity || count==512) return YR_CELL_OVERFLOW;
            const auto ref=TechnoRefs::Make(*t);
            if (!ref.registration || ref.id<=0) return YR_SIM_EXPIRED;
            hits[count++]={ref,{p.X,p.Y,0},t->House->Fetch_ID()};
        }
    }
    // Bins can change insertion order after load. Sort only returned hits,
    // never all tracked aircraft or the bins themselves.
    if (count>1) std::sort(hits,hits+count,[](const auto& l,const auto& r) {
        if (l.cell.x!=r.cell.x) return l.cell.x<r.cell.x;
        if (l.cell.y!=r.cell.y) return l.cell.y<r.cell.y;
        return l.object.id<r.object.id;
    });
    return int32_t(count);
}
int32_t Sweep(const YR_SweepV1* req,uint32_t* blocked,bool reserve) noexcept try {
    if (!req || req->struct_size<sizeof(*req) || !req->count || req->count>YR_SPACE_CELLS ||
        !req->cells || !blocked) return YR_SIM_BAD_ARGUMENT;
    if (!Available() || !N::Scenario().Accepts(req->actor.generation)) return YR_SIM_DENIED;
    auto* actor=Actor(&req->actor);
    if (!actor || !actor->House || actor->House->Fetch_ID()!=req->expected_owner ||
        !actor->Techno_Type_Class() || actor->Techno_Type_Class()->Fetch_Heap_ID()!=req->expected_type) return YR_SIM_EXPIRED;
    Claim next{CurrentProvider(),req->actor.kind,req->expected_owner,req->expected_type};
    if (reserve) {
        if (!next.provider) return YR_SIM_DENIED;
        next.cells.reserve(req->count);
    }
    uint32_t visited[256]{};
    for (uint32_t i=0;i<req->count;++i) {
        *blocked=i;
        const auto p=req->cells[i];
        auto* cell=Tile(p);
        if (!cell || (p.layer && !cell->IsBridgeTraversable)) return YR_SIM_REJECTED;
        const uint32_t key=Key(p);
        unsigned h=(key*2654435761u)>>24;
        while (visited[h] && visited[h]!=key+1) h=(h+1)&255;
        if (visited[h]) return YR_SIM_BAD_ARGUMENT;
        visited[h]=key+1;
        const int holder=Reservations().At(key);
        if (holder && holder!=req->actor.id) return YR_SIM_REJECTED;
        if (auto* hull=Hull::At(cell->CellID,p.layer!=0,true);hull && hull!=actor) return YR_SIM_REJECTED;
        unsigned n=0;
        for (auto* o=cell->Cell_Occupier(p.layer!=0);o;o=o->Next) {
            if (++n>YR_CELL_LIMIT) return YR_CELL_OVERFLOW;
            if (o!=actor && o->IsActive && !o->IsInLimbo &&
                (o->Is_Techno() || o->Fetch_RTTI()==RTTI_TERRAIN)) return YR_SIM_REJECTED;
        }
        if (reserve) next.cells.push_back(key);
    }
    *blocked=UINT32_MAX;
    if (reserve) {
        if (!Reservations().Replace(req->actor.id,std::move(next))) return YR_SIM_REJECTED;
        claimed=true;
    }
    return 1;
} catch (...) { return YR_SIM_REJECTED; }
int32_t __cdecl Check(const YR_SweepV1* req,uint32_t* blocked) { return Sweep(req,blocked,false); }
int32_t __cdecl Reserve(uint64_t token,const YR_SweepV1* req,uint32_t* blocked) {
    return Authorized(token) ? Sweep(req,blocked,true) : YR_SIM_DENIED;
}
int32_t __cdecl Release(uint64_t token,const Ref* ref) {
    if (!Authorized(token) || !CurrentProvider()) return YR_SIM_DENIED;
    if (!Actor(ref)) return YR_SIM_EXPIRED;
    const auto it=Reservations().actors.find(ref->id);
    if (it==Reservations().actors.end() || it->second.provider!=CurrentProvider()) return YR_SIM_REJECTED;
    Reservations().ReleaseCells(ref->id);
    claimed=!Reservations().Empty();
    return 1;
}
int32_t __cdecl Claimant(uint64_t generation,Point p,Ref* out) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!out || !Tile(p)) return YR_SIM_BAD_ARGUMENT;
    const int id=Reservations().At(Key(p));
    if (!id) { *out={}; return 1; }
    auto* node=TargetTracker.Find_Index(id);
    if (!node || !node->Data || !node->Data->Is_Techno()) return YR_SIM_EXPIRED;
    const auto ref=TechnoRefs::Make(*static_cast<TechnoClass*>(node->Data));
    auto* actor=Actor(&ref);
    if (!actor || !actor->House || actor->House->Fetch_ID()!=Reservations().actors.at(id).owner) return YR_SIM_EXPIRED;
    *out=ref;
    return 1;
}
int32_t __cdecl Waypoint(uint64_t generation,int32_t index,int32_t layer,Point* out) {
    if (!Available() || !N::Scenario().Accepts(generation)) return YR_SIM_DENIED;
    if (!out || index<0 || unsigned(layer)>1) return YR_SIM_BAD_ARGUMENT;
    Cell at;
    if (!Scen || !Scen->WaypointAt(index,at) || !Tile({at.X,at.Y,layer})) return YR_SIM_REJECTED;
    *out={at.X,at.Y,layer};
    return 1;
}
int32_t __cdecl ForceTrack(uint64_t token,const YR_TrackOrderV1* req) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!req || req->struct_size<sizeof(*req) || req->actor.kind!=YR_TECHNO_UNIT ||
        req->track< -1 || req->offset_x< -128 || req->offset_x>127 || req->offset_y< -128 || req->offset_y>127)
        return YR_SIM_BAD_ARGUMENT;
    auto* unit=static_cast<UnitClass*>(Actor(&req->actor));
    if (!unit || !unit->House || unit->House->Fetch_ID()!=req->expected_owner ||
        unit->Class->Fetch_Heap_ID()!=req->expected_type) return YR_SIM_EXPIRED;
    if (!unit->Locomotion || !N::Orders::CanOrder(*unit) || unit->In_Air() ||
        unit->Locomotion->Is_Moving()) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    ILocomotionPtr loco=unit->Locomotion;
    IPersistPtr persist(loco);
    CLSID cls{};
    if (!persist || FAILED(persist->GetClassID(&cls))) return YR_SIM_REJECTED;
    if (cls!=CLSID_DriveLocomotion && cls!=CLSID_ShipLocomotion) return YR_SIM_REJECTED;
    if (req->track==-1) {
        loco->Force_Track(-1,COORD_NONE);
        return loco->Get_Track_Number()==-1 ? 1 : YR_SIM_REJECTED;
    }
    if (!(cls==CLSID_DriveLocomotion ? DriveLocomotionClass::Has_Track(req->track) :
        ShipLocomotionClass::Has_Track(req->track))) return YR_SIM_BAD_ARGUMENT;
    const auto p=req->destination;
    auto* dest=Tile(p);
    if (!dest || (p.layer && !dest->IsBridgeTraversable) || bool(p.layer)!=unit->IsOnBridge ||
        unit->Can_Enter_Cell(dest,FACING_NONE,dest->Height+(p.layer?BRIDGE_CELL_HEIGHT:0))!=MOVE_OK)
        return YR_SIM_REJECTED;
    Coord at=dest->Center_Coord();
    at.X+=req->offset_x;
    at.Y+=req->offset_y;
    if (p.layer) at.Z+=BRIDGE_CELL_HEIGHT*LEVEL_LEPTON_H;
    const int previous=loco->Get_Track_Number();
    if (previous!=-1) return YR_SIM_REJECTED;
    loco->Force_Track(req->track,at);
    if (Actor(&req->actor)!=unit || unit->Locomotion!=loco) return YR_SIM_EXPIRED;
    if (loco->Get_Track_Number()==req->track && Coord(loco->Head_To_Coord())==at) return 1;
    loco->Force_Track(-1,COORD_NONE);
    return YR_SIM_REJECTED;
}
#include "yrpp_a_actions.inc"
int MissionBoard(TechnoClass& host,FootClass& rider) {
    if (!host.Techno_Type_Class()) return 0;
    const auto distance=FastBoardDistance(*host.Techno_Type_Class());
    if (!distance) return 0;
    if (host.Fetch_RTTI()==RTTI_BUILDING) {
        auto& site=static_cast<BuildingClass&>(host);
        const auto* type=site.Class;
        const bool infantry=rider.Fetch_RTTI()==RTTI_INFANTRY;
        if (!type || !Movement(*type,YR_MOVE_BUILDING_ENTER,0) || !site.IsAbsorbAllowed() ||
            !(infantry ? type->InfantryAbsorb : rider.Fetch_RTTI()==RTTI_UNIT && type->UnitAbsorb)) return 0;
        // The native absorber owns its cargo, count and power bookkeeping.
        // Never send a building through a unit's transporter/gunner path.
        const auto ready=[&] {
            return site.Class==type && site.House && rider.House && site.IsOn &&
                !site.IsBeingWarpedOut() && !site.IsWarpingIn() &&
                rider.CurrentMission==MISSION_ENTER && rider.MissionQueue==MISSION_NONE &&
                (rider.NavCom==&site || rider.ArchiveTarget==&site || rider.ContainsLink(&site)) &&
                !rider.IsInLimbo && !rider.IsOnBridge && !rider.In_Air() && !rider.Is_Immobilized() &&
                !rider.IsMindControlled() && !rider.IsTethered && !rider.IsInTransport && !rider.Transporter &&
                WithinBoardDistance(site,rider,distance) && site.Accepts_Passenger(&rider);
        };
        if (!ready()) return 0;
        const auto carrier=TechnoRefs::Make(site),member=TechnoRefs::Make(rider);
        if (Actor(&carrier)!=&site || Actor(&member)!=&rider) return 0;
        const auto* child=rider.Techno_Type_Class();
        const auto status=CheckBoardingRadio(&carrier,&member,&site,&rider);
        if (status==YR_SIM_EXPIRED || child!=rider.Techno_Type_Class() || site.Class!=type) return 1;
        if (status!=1 || !ready() || FastBoardDistance(*type)!=distance) return 0;
        const auto where=rider.Center_Coord();
        if (!YR::Game::PassengerLimbo::Enter(rider)) return 1;
        rider.QueueUpToEnter=nullptr;
        rider.ArchiveTarget=nullptr;
        rider.MissionAccumulateTime=0;
        rider.sub_70DE00(0);
        rider.SetCurrentWeaponStage(0);
        if (infantry) {
            rider.Absorbed=true;
            if (rider.CountedAsOwnedSpecial) {
                --rider.House->CurInfantry;
                rider.CountedAsOwnedSpecial=false;
            }
        }
        if (!type->Tunnel.ID) {
            const int sound=type->EnterBioReactorSound;
            VocClass::PlayAt(sound>=0 ? sound : Rule->EnterBioReactorSound,where,0);
        }
        site.Absorb_Passenger(&rider);
        rider.Hidden();
        if (type->ExtraPower>0) site.House->RecalcPower=true;
        return 1;
    }
    if (host.Fetch_RTTI()!=RTTI_UNIT) return 0;
    if (&host==&rider || !FastBoardReady(static_cast<UnitClass&>(host),rider,distance)) return -1;
    const auto carrier=TechnoRefs::Make(host),member=TechnoRefs::Make(rider);
    if (!carrier.registration || !member.registration) return -1;
    const auto status=BoardChecked(&carrier,&member,distance);
    // A radio callback can invalidate either actor. Never continue docking
    // with a borrowed pointer after that callback changed its identity.
    return status==1 || status==YR_SIM_EXPIRED ? 1 : -1;
}
int ReserveDock(UnitClass& u,BuildingClass& site) {
    // The mission has already selected a compatible dock. Only inspect
    // this pair's native radio slots, never repeat the house dock search.
    if (!u.Class || !ReserveDockEnabled(*u.Class) || !site.Class ||
        !(site.Class->IsRefinery || site.Class->IsWeeder) || !u.House || site.House!=u.House ||
        u.CurrentMission!=MISSION_HARVEST || u.MissionQueue!=MISSION_NONE || u.NavCom ||
        !u.RadioLinkCount() || !site.RadioLinkCount()) return 0;
    const auto truck=TechnoRefs::Make(u),dock=TechnoRefs::Make(site);
    if (!truck.registration || !dock.registration || Actor(&truck)!=&u || Actor(&dock)!=&site) return 0;
    // Never let HELLO evict an unrelated radio link. An existing mutual
    // reservation requires no new call and must not be rolled back below.
    if (u.HasAnyLink()) return u.ContainsLink(&site) && site.ContainsLink(&u) ? 1 : 0;
    if (site.HasAnyLink() && !site.ContainsLink(&u)) return 0;
    const auto* owner=u.House;
    const auto* model=u.Class;
    const auto* refinery=site.Class;
    const int state=u.Status;
    const bool accepted=u.Transmit_Message(RADIO_HELLO,&site)==RADIO_ROGER;
    if (Actor(&truck)!=&u || Actor(&dock)!=&site) return -1;
    const bool changed=u.House!=owner || site.House!=owner || u.Class!=model || site.Class!=refinery ||
        u.CurrentMission!=MISSION_HARVEST || u.MissionQueue!=MISSION_NONE || u.Status!=state || u.NavCom;
    if (accepted && u.ContainsLink(&site)) {
        if (!changed && site.ContainsLink(&u)) return 1;
        u.Transmit_Message(RADIO_OVER_OUT,&site);
        return -1;
    }
    return changed ? -1 : 0;
}

bool TryQuickUnload(UnitClass& u) {
    if (!u.Class || ReadOnlyScope::Active()) return false;
    const auto binding=QuickRule(*u.Class);
    if (!binding.receipt || !u.House || u.IsInLimbo || !u.IsActive || u.Strength<=0 ||
        u.CurrentMission!=MISSION_HARVEST || u.MissionQueue!=MISSION_NONE ||
        u.IsDumping || u.IsDeactivated() || u.Is_Immobilized() || u.IsOnBridge ||
        u.In_Air() || u.Storage.First_Used_Slot()<0) return false;
    // Arrival is based on occupied foundation cells, not the building center.
    // Inspect only the eight neighboring cells and the miner's native Dock list.
    BuildingClass* dock=nullptr;
    const Cell origin=u.Get_Coord();
    const int start=Battle::UnitRule(YR_B_RULE_DOCK_START,u,nullptr,0,0,FACING_COUNT-1);
    for (int i=0;i<FACING_COUNT;++i) {
        const auto* tile=N::Space::Lookup(Map,Adjacent_Cell(origin,FacingType((start+i)%FACING_COUNT)));
        auto* b=tile ? tile->Cell_Building() : nullptr;
        if (b && b->IsActive && !b->IsInLimbo && b->Strength>0 && !b->DestructionSettled &&
            b->House==u.House && !b->IsBeingWarpedOut() && b->CurrentMission!=MISSION_DECONSTRUCTION &&
            b->Class && u.Class->Dock.Is_In_List(b->Class) &&
            Battle::UnitRule(YR_B_RULE_DOCK_ALLOW,u,b,1,0,1,(start+i)%FACING_COUNT)) {
            dock=b;
            break;
        }
    }
    if (!dock) return false;
    auto& owner=*u.House;
    YR_QuickUnloadV1 result{sizeof(result),0,TechnoRefs::Make(u),TechnoRefs::Make(*dock)};
    if (!result.vehicle.registration || !result.dock.registration) return false;
    // Validate all four native slots before any debit. A counter exchange
    // may consume only a fraction. Never offer that fraction a second time.
    for (int i=0;i<4;++i) {
        const float amount=u.Storage.Get_Amount(i);
        if (!std::isfinite(amount) || amount<0 || (amount>0 && (i>=Tiberiums.Count() || !Tiberiums[i]))) return false;
        result.removed[i]=amount;
    }
    int count=0;
    if (!u.Class->Weeder) {
        count=TechnoPolicy::OrePurifierCount(owner,owner.NumOrePurifiers);
        count=Counters::VirtualPurifierCount(owner,count);
        if (!owner.IsHuman && Session.Type!=GAME_NORMAL)
            count=int((std::min)(int64_t(INT_MAX),int64_t(count)+owner.AI_Rule_Value(Rule->AIVirtualPurifiers)));
    }
    const int before=owner.Credits;
    const bool exchange=!u.Class->Weeder && Counters::Active(YR_CT_HARVEST);
    int quoted=-1;
    if (binding.quote && !exchange && !u.Class->Weeder) {
        const auto* truck=u.Class;
        const auto* refinery=dock->Class;
        YR_QuickQuoteV1 input{sizeof(input),before,result.vehicle,result.dock};
        input.multiplier=double(count*Rule->PurifierBonus);
        // The ABI needs every occupied slot before issuing one quote. There
        // are exactly four. Never borrow a storage or type pointer across it.
        for (int i=0;i<4;++i) {
            input.amount[i]=result.removed[i];
            if (input.amount[i]) input.price[i]=Tiberiums[i]->CreditValue;
        }
        YR_QuickCashV1 answer{sizeof(answer)};
        int accepted;
        {
            ReadOnlyScope guard;
            accepted=binding.quote(binding.user,&input,&answer);
        }
        if (Actor(&result.vehicle)!=&u || Actor(&result.dock)!=dock ||
            u.Class!=truck || dock->Class!=refinery || u.House!=&owner || dock->House!=&owner ||
            owner.Credits!=before || u.CurrentMission!=MISSION_HARVEST || u.MissionQueue!=MISSION_NONE ||
            u.IsDumping || dock->CurrentMission==MISSION_DECONSTRUCTION) return false;
        const auto live=QuickRule(*truck);
        if (live.quote!=binding.quote || live.receipt!=binding.receipt || live.user!=binding.user) return false;
        int64_t total=0;
        bool valid=accepted==1 && answer.struct_size==sizeof(answer);
        // Recheck even on refusal. No calls out between this check and the
        // four native Decrease_Amount operations, which subtract exactly.
        for (int i=0;i<4;++i) {
            if (u.Storage.Get_Amount(i)!=result.removed[i]) return false;
            if (answer.cash[i]<0 || (!result.removed[i] && answer.cash[i])) valid=false;
            total+=answer.cash[i];
        }
        if (valid && total<=INT_MAX && total+before<=INT_MAX) quoted=int(total);
    }
    bool changed=false;
    for (int i=0;i<4;++i) {
        if (!result.removed[i]) continue;
        if (exchange) {
            i=Counters::Unload(u.Storage,&owner,i,changed,dock);
            if (i<0) break;
        }
        const float amount=u.Storage.Decrease_Amount(result.removed[i],i);
        if (!(amount>0)) continue;
        changed=true;
        if (u.Class->Weeder) owner.Harvested_Weed(int(amount),i);
        else if (quoted<0) AresIncome::Deposit(owner,*dock,amount,i,float(count)*Rule->PurifierBonus*amount);
    }
    if (!changed) return false;
    if (quoted>0) owner.Refund_Money(quoted);
    result.cash_delta=int64_t(owner.Credits)-before;
    for (int i=0;i<4;++i) result.removed[i]-=u.Storage.Get_Amount(i);
    if (u.Storage.First_Used_Slot()<0) {
        result.completed=1;
        u.Status=0; // LOOKING
        u.Assign_Destination(nullptr,false);
    }
    if (Actor(&result.vehicle)!=&u || !u.Class) return true;
    const auto live=QuickRule(*u.Class);
    if (live.receipt==binding.receipt && live.user==binding.user) {
        ReadOnlyScope guard;
        live.receipt(live.user,&result);
    }
    return true;
}

bool ValidateClaims() noexcept {
    // Only persisted reservation endpoints, once per save or restore.
    // Resolve through the tracker and require the same checks for both indexes.
    auto valid=[](int id,int owner,int kind,int type=-1) {
        auto* node=TargetTracker.Find_Index(id);
        if (!node || !node->Data || !node->Data->Is_Techno() || !node->Registration) return false;
        auto& t=*static_cast<TechnoClass*>(node->Data);
        const auto* definition=t.Techno_Type_Class();
        return definition && (type<0 || definition->Fetch_Heap_ID()==type) &&
            t.Fetch_ID()==id && t.IsActive && !t.IsInLimbo && !t.DestructionSettled &&
            t.Strength>0 && t.House && t.House->Fetch_ID()==owner &&
            TechnoRefs::Make(N::TechnoRef{N::Scenario().generation,id,t.Fetch_RTTI(),node->Registration}).kind==kind;
    };
    for (auto& [id,d]:Reservations().clients)
        if (!valid(id,d.clientOwner,d.clientKind) || !valid(d.host,d.hostOwner,d.hostKind)) return false;
    for (auto& [id,c]:Reservations().actors) {
        if (c.type<0 || !valid(id,c.owner,c.kind,c.type)) return false;
        for (uint32_t k:c.cells) {
            const auto point=ClaimCells::Decode(k);
            auto* tile=Tile(point);
            if (!tile || (point.layer && !tile->IsBridgeTraversable)) return false;
        }
    }
    return true;
}
const YR_SpaceV1* SpaceService() noexcept {
    static constexpr YR_SpaceV1 table{sizeof(table),Range,Check,Reserve,Release,Claimant,Waypoint,ForceTrack,DockRequest,Holder,Pose,AirRange,Bridge,Mobile,OverlapsRect};
    return &table;
}
int32_t PlaceFromAnimation(const YR_PlacementV1& request,YR_TechnoRefV1* out) noexcept {
    if (!Available() || !Active() || ReadOnlyScope::Active() ||
        N::Scenario().phase!=N::Phase::Running) return YR_SIM_DENIED;
    return PlaceChecked(&request,out,true);
}
int32_t PlaceWreck(const YR_PlacementV1& request, YR_TechnoRefV1* out) noexcept {
    if (!out) return YR_SIM_BAD_ARGUMENT;
    *out={};
    if (!Available() || !Active() || ReadOnlyScope::Active() ||
        N::Scenario().phase!=N::Phase::Running) return YR_SIM_DENIED;
    if (request.struct_size<sizeof(request)) return YR_SIM_BAD_ARGUMENT;
    return PlaceChecked(&request,out,false,true);
}
const YR_WorldV1* World() noexcept {
    static constexpr YR_WorldV1 table{sizeof(table),Manifest,Board,Unload,Convert,Order,Spawn,Occupancy,
        Garrison,ReleaseBoarding,Footprint};
    return &table;
}
}
