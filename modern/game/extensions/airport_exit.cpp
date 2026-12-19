// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "airport_exit.h"
#include "service_lookup.h"
#include "production_dispatch.h"
#include "rules_session.h"
#include "globals.h"
#include "building.h"
#include "builtype.h"
#include "techtype.h"
#include "unit.h"
#include "cell.h"
#include "mouse.h"
#include "ilocos.h"
#include <map>
#include <climits>
namespace GameExtensions::AirportExit {
namespace {
// Immutable type configuration; no world-object scan or per-frame allocation.
std::map<const TechnoTypeClass*,Coord> offsets;
std::map<const TechnoTypeClass*,int> distances;
const PhobosAirportExitV1* Service() {
    const auto* p=Lookup<PhobosAirportExitV1>(PH_AIRPORT_EXIT_SERVICE,1);
    return p && p->semantics==1 && p->configure ? p : nullptr;
}
}
bool Available() { return Service()!=nullptr; }
void Clear() { offsets.clear(); distances.clear(); }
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
        if (p && p->struct_size>=sizeof(PhobosAircraftEntryV1)) {
            const auto* ext=reinterpret_cast<const PhobosAircraftEntryV1*>(p);
            int32_t value{};
            if (ext->distance && ext->distance(&cfg,has,type.Name(),&value) && value>=-262144 && value<=262144)
                distances.emplace(&type,value);
        }
    }
    int32_t xyz[3]{};
    if (p && p->configure(&cfg,has,type.Name(),type.Fetch_RTTI()==RTTI_BUILDINGTYPE,xyz))
        offsets.emplace(&type,Coord(xyz[0],xyz[1],xyz[2]));
}
int Release(BuildingClass& site,TechnoClass& product) {
    const auto* d=Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1);
    const auto* type=product.Techno_Type_Class();
    if (!RulesActive() || !Available() || !d || !d->airport || !d->from_airport || !d->airport_allows ||
        !type || type->Fetch_RTTI()!=RTTI_UNITTYPE || type->Naval ||
        !IsEqualCLSID(type->Locomotor,CLSID_JumpjetLocomotion) ||
        !d->from_airport(d->state,type->Name()) || !d->airport(d->state,site.Class->Name()) ||
        site.Class->ToBuild!=RTTI_AIRCRAFTTYPE || site.Class->IsWeaponsFactory || site.Class->Naval) return 0;
    if (!d->airport_allows(d->state,site.Class->Name(),type->Name()) || !product.IsInLimbo) return 1;
    Coord offset=site.Class->ExitCoordinate;
    if (auto it=offsets.find(site.Class); it!=offsets.end()) offset=it->second;
    if (auto it=offsets.find(type); it!=offsets.end()) offset=it->second;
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
