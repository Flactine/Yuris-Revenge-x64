// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define PH_AIRPORT_EXIT_SERVICE "Phobos.AirportExit"
#pragma pack(push,8)
struct PhobosAirportExitV1 {
    uint32_t struct_size, semantics;
    // Building: JumpjetExitCoord then ExitCoord; product: ExitCoord.
    // Explicit map empties clear that tag. No engine pointers cross the ABI.
    int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,int32_t* xyz);
};
struct PhobosAircraftEntryV1 {
    PhobosAirportExitV1 base;
    // Optional fixed spawn distance in signed leptons. Zero is explicit.
    int32_t (__cdecl *distance)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t*);
};
// Phobos.AirportExit ABI 1, semantics 1. Offline synchronous calls only.
// Check struct_size. Return 1 and a terminated type ID (empty disables),
// otherwise retain the prior mapping. Host resolves and checks locomotion.
struct YR_AirportProxyV1 { uint32_t struct_size; char type[128]; };
struct YR_AirportPlansV1 {
    PhobosAircraftEntryV1 base;
    int32_t (__cdecl *proxy)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_AirportProxyV1*);
};
#pragma pack(pop)

class BuildingClass;
class Coord;
class UnitTypeClass;
class UnitClass;
class TechnoClass;
class TechnoTypeClass;
namespace GameExtensions::AirportExit {
bool Available();
// Land weapons factories keep their own door animation and production accounting.
bool FactoryPosition(const BuildingClass&,TechnoClass&,Coord&);
bool DirectExit(const BuildingClass&,const TechnoClass&);
void Dispatch(BuildingClass&,UnitClass&);
UnitTypeClass* Proxy(const TechnoTypeClass*);
int ReleaseProxy(BuildingClass&,TechnoClass&,const TechnoTypeClass&);
void Configure(const YR_SidebarConfigV2&,const TechnoTypeClass&,YR_EntryExistsV1);
void Clear();
bool DistanceFromTarget(const TechnoTypeClass*,int& leptons);
// 0 = not handled, 1 = blocked/retry, 2 = released.
int Release(BuildingClass&,TechnoClass&);
}
