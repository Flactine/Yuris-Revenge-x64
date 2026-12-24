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
#include <map>
#include <climits>
namespace GameExtensions::AirportExit {
namespace {
// Immutable type configuration; no world-object scan or per-frame allocation.
std::map<const TechnoTypeClass*,Coord> offsets;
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
    if (unsigned(cell.X)>=MAP_CELL_W || unsigned(cell.Y)>=MAP_CELL_H ||
        !Map.Is_Valid(cell) || !Map.In_Local_Radar(cell,false)) return 1;
    if (!product.Unlimbo(exit,DIR_E)) {
        // Reuse the native exit-list / footprint search only after a blocked
        // configured position. No persistent world-object index is needed.
        const Cell alternate=site.Find_Exit_Cell(&product,CELL_NONE);
        if (alternate==CELL_NONE || !Map.Is_Valid(alternate) || !Map.In_Local_Radar(alternate,false)) return 1;
        auto coord=Map[alternate].Center_Coord();
        if (Map[alternate].IsUnderBridge && Map[alternate].IsBridgeTraversable) coord.Z+=BRIDGE_LEPTON_HEIGHT;
        if (!product.Unlimbo(coord,DIR_E)) return 1;
    }
    if (site.ArchiveTarget) {
        product.Assign_Destination(site.ArchiveTarget);
        product.QueueMission(MISSION_MOVE,true);
    } else product.QueueMission(MISSION_GUARD,true);
    return 2;
}
}
