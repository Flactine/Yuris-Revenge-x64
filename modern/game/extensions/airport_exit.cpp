// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "airport_exit.h"
#include "optional_policies.h"
#include "yrpp_b3_policy.inc"
#include "../production_index.h"
#include "service_lookup.h"
#include "production_dispatch.h"
#include "rules_session.h"
#include "globals.h"
#include "building.h"
#include "builtype.h"
#include "techtype.h"
#include "unit.h"
#include "unittype.h"
#include "cell.h"
#include "mouse.h"
#include "ilocos.h"
#include "jumpjet.h"
#include <map>
#include <unordered_set>
#include <vector>
#include <climits>
namespace GameExtensions::AirportExit {
namespace {
// Immutable type configuration; no world-object scan or per-frame allocation.
std::map<const TechnoTypeClass*,Coord> offsets;
std::map<const BuildingTypeClass*,std::vector<Cell>> perimeters;
std::map<const TechnoTypeClass*,UnitTypeClass*> proxies;
std::map<const TechnoTypeClass*,int> distances;
const PhobosAirportExitV1* Service() {
    const auto* p=Lookup<PhobosAirportExitV1>(PH_AIRPORT_EXIT_SERVICE,1);
    return p && p->semantics==1 && p->configure ? p : nullptr;
}
}
bool Available() { return Service()!=nullptr; }
void Clear() {
    offsets.clear();
    perimeters.clear();
    distances.clear();
    proxies.clear();
    ProductionIndex::InvalidatePads();
}
UnitTypeClass* Proxy(const TechnoTypeClass* type) {
    if (proxies.empty() || !type || type->Fetch_RTTI()!=RTTI_AIRCRAFTTYPE) return nullptr;
    const auto it=proxies.find(type);
    return it!=proxies.end() && RulesActive() && Service() ? it->second : nullptr;
}
bool DistanceFromTarget(const TechnoTypeClass* type,int& leptons) {
    if (!type || distances.empty() || !RulesActive() || !Service()) return false;
    const auto it=distances.find(type);
    if (it==distances.end()) return false;
    leptons=it->second;
    return true;
}
void Configure(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type,YR_EntryExistsV1 has) {
    offsets.erase(&type);
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE)
        perimeters.erase(static_cast<const BuildingTypeClass*>(&type));
    const auto* p=Service();
    if (type.Fetch_RTTI()==RTTI_AIRCRAFTTYPE) {
        distances.erase(&type);
        proxies.erase(&type);
        char target[128]{};
        const auto* ext=p && RulesActive() ? Policies::Tail<YR_AirportPlansV1>(PH_AIRPORT_EXIT_SERVICE) : nullptr;
        YR_AirportProxyV1 choice{sizeof(choice),{}};
        const bool planned=ext && &ext->base.base==p && ext->proxy &&
            ext->proxy(&cfg,has,type.Name(),&choice)==1 && choice.struct_size==sizeof(choice) &&
            std::memchr(choice.type,0,sizeof(choice.type)) && RulesActive();
        if (planned) std::memcpy(target,choice.type,sizeof(target));
        if ((planned || (p && cfg.read && (cfg.read(cfg.context,YR_INI_MAP,type.Name(),"ThisIsAJumpjet",target,sizeof target) ||
            cfg.read(cfg.context,YR_INI_RULES,type.Name(),"ThisIsAJumpjet",target,sizeof target)))) &&
            *target && std::memchr(target,0,sizeof target)) {
            const int id=UnitTypeClass::From_Name(target);
            auto* unit=unsigned(id)<unsigned(UnitTypes.Count()) ? UnitTypes[id] : nullptr;
            if (unit && !unit->Naval && IsEqualCLSID(unit->Locomotor,CLSID_JumpjetLocomotion))
                proxies.emplace(&type,unit);
        }
        if (p && p->struct_size>=sizeof(PhobosAircraftEntryV1) &&
            GameModule().FindService(PH_AIRPORT_EXIT_SERVICE,1,sizeof(PhobosAircraftEntryV1))==p) {
            const auto* entry=reinterpret_cast<const PhobosAircraftEntryV1*>(p);
            int32_t value{};
            if (entry->distance && entry->distance(&cfg,has,type.Name(),&value) && value>=-262144 && value<=262144)
                distances.emplace(&type,value);
        }
    }
    int32_t xyz[3]{};
    if (p && p->configure(&cfg,has,type.Name(),type.Fetch_RTTI()==RTTI_BUILDINGTYPE,xyz))
        offsets.emplace(&type,Coord(xyz[0],xyz[1],xyz[2]));
}
static bool WeaponsOffset(const BuildingTypeClass& site,const TechnoTypeClass& type,Coord& offset) {
    if (offsets.empty() || type.Fetch_RTTI()!=RTTI_UNITTYPE || !RulesActive() || !Available()) return false;
    // Phobos caches the building's JumpjetExitCoord with ExitCoord as fallback.
    // Only Jumpjet locomotors may use that combined value.
    if (auto item=offsets.find(&type); item!=offsets.end()) {
        offset=item->second;
        return true;
    }
    const auto factory=offsets.find(&site);
    if (factory==offsets.end()) return false;
    if (IsEqualCLSID(type.Locomotor,CLSID_JumpjetLocomotion)) offset=factory->second;
    else if (site.ExitCoordinate!=COORD_NONE) offset=site.ExitCoordinate;
    else return false;
    return true;
}

static bool Outside(const BuildingClass& site,Cell cell) {
    const auto origin=site.Get_Cell();
    return unsigned(cell.X-origin.X)>=unsigned(site.Class->Width()) ||
           unsigned(cell.Y-origin.Y)>=unsigned(site.Class->Height());
}

bool FactoryPosition(const BuildingClass& site,TechnoClass& product,Coord& result) {
    const auto* type=product.Techno_Type_Class();
    Coord offset;
    if (!type || !WeaponsOffset(*site.Class,*type,offset)) {
        result=site.Exit_Coord(0);
        return true;
    }
    const auto base=site.Get_Coord();
    const auto x=int64_t(base.X)+offset.X, y=int64_t(base.Y)+offset.Y, z=int64_t(base.Z)+offset.Z;
    // Validate before narrowing to Cell or entering the ScenarioInit scope,
    // which bypasses the normal occupation check for the factory footprint.
    if (x<0 || x>=MAP_CELL_W*CELL_LEPTON_W || y<0 || y>=MAP_CELL_H*CELL_LEPTON_H ||
        z<INT_MIN || z>INT_MAX) return false;
    result=Coord(int(x),int(y),int(z));
    const Cell cell=result.As_Cell();
    if (!Map.Is_Valid(cell) || !Map.In_Local_Radar(cell,false)) return false;
    if (IsEqualCLSID(type->Locomotor,CLSID_JumpjetLocomotion)) {
        auto& tile=Map[cell];
        const auto* building=tile.Cell_Building();
        return !tile.Jumpjet && (!building || building==&site);
    }
    return !Outside(site,cell) || product.Can_Enter_Cell(&Map[cell],FACING_NONE,-1,nullptr,false)==MOVE_OK;
}

bool DirectExit(const BuildingClass& site,const TechnoClass& product) {
    if (product.Fetch_RTTI()!=RTTI_UNIT || site.Class->Naval) return false;
    const auto* type=product.Techno_Type_Class();
    Coord offset;
    if (!type || !WeaponsOffset(*site.Class,*type,offset)) return false;
    // Ground vehicles inside the building still need the factory drive track.
    return IsEqualCLSID(type->Locomotor,CLSID_JumpjetLocomotion) || Outside(site,product.Get_Cell());
}

void Dispatch(BuildingClass& site,UnitClass& unit) {
    // A high spawn can enter hover without crossing the ascent callback.
    // Release the door first, so that neither that callback nor a door retry
    // can replace the rally order with a scatter or a ground waypoint.
    auto* target=site.Fetch_Archive_Target();
    site.Transmit_Message(RADIO_OVER_OUT,&unit);
    unit.Assign_Archive_Target(nullptr);
    if (unit.Class->Harvester || unit.Class->Weeder) {
        if (target) unit.Assign_Destination(target,true);
        unit.QueueMission(MISSION_HARVEST,true);
        return;
    }
    if (!target && !Outside(site,unit.Get_Cell())) {
        const auto exit=site.Find_Exit_Cell(&unit,CELL_NONE);
        if (exit!=CELL_NONE && Map.Is_Valid(exit)) target=&Map[exit];
    }
    if (target) {
        unit.Assign_Destination(target,true);
        unit.QueueMission(MISSION_MOVE,true);
    } else {
        unit.QueueMission(MISSION_GUARD,true);
        if (auto* jet=JumpjetLocomotionClass::From(unit.Locomotion)) jet->Take_Off_Here();
    }
}

static int Place(BuildingClass&,TechnoClass&,const TechnoTypeClass*);
int Release(BuildingClass& site,TechnoClass& product) {
    const auto* d=Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1);
    const auto* type=product.Techno_Type_Class();
    if (!RulesActive() || !Available() || !d || !d->airport || !d->from_airport || !d->airport_allows ||
        !type || type->Fetch_RTTI()!=RTTI_UNITTYPE || type->Naval ||
        !IsEqualCLSID(type->Locomotor,CLSID_JumpjetLocomotion) ||
        !d->from_airport(d->state,type->Name()) || !d->airport(d->state,site.Class->Name()) ||
        site.Class->ToBuild!=RTTI_AIRCRAFTTYPE || site.Class->IsWeaponsFactory || site.Class->Naval) return 0;
    if (!d->airport_allows(d->state,site.Class->Name(),type->Name()) || !product.IsInLimbo) return 1;
    return Place(site,product,nullptr);
}
int ReleaseProxy(BuildingClass& site,TechnoClass& product,const TechnoTypeClass& order) {
    if (site.Class->ToBuild!=RTTI_AIRCRAFTTYPE || !product.IsInLimbo ||
        Proxy(&order)!=product.Techno_Type_Class()) return 1;
    return Place(site,product,&order);
}
// Custom foundations can have a non-null, empty ExitList. Their bounding
// box also misses recessed cells. On the first blocked exit per type, derive
// the four-neighbour perimeter from actual foundation tiles in Phobos order.
// The set is only for membership. Its iteration order never affects play.
// Reconfiguration/load clears these relative offsets. Never cache occupancy.
static const std::vector<Cell>& Perimeter(const BuildingTypeClass& type) {
    auto [it,inserted]=perimeters.try_emplace(&type);
    auto& result=it->second;
    if (!inserted) return result;
    const auto* cells=type.Occupy_List(false);
    if (!cells) return result;
    const Cell adjacent[]={Cell(0,1),Cell(1,0),Cell(0,-1),Cell(-1,0)};
    auto key=[](Cell c) { return (uint32_t(uint16_t(c.Y))<<16) | uint16_t(c.X); };
    std::unordered_set<uint32_t> seen;
    for (auto* p=cells; *p!=REFRESH_EOL; ++p) seen.insert(key(*p));
    for (auto* p=cells; *p!=REFRESH_EOL; ++p) {
        for (auto d:adjacent) {
            const Cell offset=*p+d;
            if (seen.insert(key(offset)).second) result.push_back(offset);
        }
    }
    return result;
}

static bool Open(Cell cell) {
    if (unsigned(cell.X)>=MAP_CELL_W || unsigned(cell.Y)>=MAP_CELL_H ||
        !Map.Is_Valid(cell) || !Map.In_Local_Radar(cell,false)) return false;
    auto& tile=Map[cell];
    return !tile.Jumpjet && !tile.Cell_Building();
}

static bool Alternate(BuildingClass& site,TechnoClass& product,Cell tried) {
    auto place=[&](Cell at) {
        if (at==CELL_NONE || at==tried || !Open(at)) return false;
        auto& tile=Map[at];
        if (product.Can_Enter_Cell(&tile,FACING_NONE,-1,nullptr,false)!=MOVE_OK) return false;
        auto pos=tile.Center_Coord();
        if (tile.IsUnderBridge && tile.IsBridgeTraversable) pos.Z+=BRIDGE_LEPTON_HEIGHT;
        return product.Unlimbo(pos,DIR_E);
    };
    const Cell preferred=site.Find_Exit_Cell(&product,CELL_NONE);
    if (place(preferred)) return true;
    // Retry only on a paid exit attempt. Every adjacent tile may be blocked
    // independently. Stop at the first success, without scanning the map.
    const Cell origin=site.Get_Cell();
    for (auto delta:Perimeter(*site.Class)) {
        if (!product.IsInLimbo) return false;
        const Cell at=origin+delta;
        if (at!=preferred && place(at)) return true;
    }
    return false;
}

static int Place(BuildingClass& site,TechnoClass& product,const TechnoTypeClass* order) {
    const auto* type=product.Techno_Type_Class();
    if (!type) return 1;
    Coord offset=site.Class->ExitCoordinate;
    const auto factory=offsets.find(site.Class);
    const auto productOffset=offsets.find(type);
    const auto orderOffset=order ? offsets.find(order) : offsets.end();
    const unsigned mask=1u | (factory!=offsets.end() ? 2u : 0u) |
        (productOffset!=offsets.end() ? 4u : 0u) | (orderOffset!=offsets.end() ? 8u : 0u);
    switch (B3::AirportOffset(type->Name(),site.Fetch_ID(),Frame,mask,order!=nullptr)) {
    case 1: offset=factory->second; break;
    case 2: offset=productOffset->second; break;
    case 3: offset=orderOffset->second; break;
    }
    const auto base=site.Get_Coord();
    auto add=[](int a,int b) { const auto v=int64_t(a)+b; return int(v<INT_MIN ? INT_MIN : v>INT_MAX ? INT_MAX : v); };
    Coord exit(add(base.X,offset.X),add(base.Y,offset.Y),add(base.Z,offset.Z));
    const Cell cell=exit.As_Cell();
    if (!Open(cell) || !product.Unlimbo(exit,DIR_E)) {
        if (!product.IsInLimbo || !Alternate(site,product,cell)) return 1;
    }
    auto& unit=static_cast<UnitClass&>(product);
    if (site.ArchiveTarget) {
        unit.Assign_Destination(site.ArchiveTarget);
        if (unit.Locomotion && unit.Locomotion->Is_Moving()) {
            unit.QueueMission(MISSION_MOVE,true);
            return 2;
        }
    }
    // No rally, or a rejected destination. Do not leave a hover unit grounded.
    unit.QueueMission(MISSION_GUARD,true);
    if (auto* jet=JumpjetLocomotionClass::From(unit.Locomotion)) jet->Take_Off_Here();
    return 2;
}
}
