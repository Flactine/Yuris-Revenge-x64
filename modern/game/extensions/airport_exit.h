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
#pragma pack(pop)

class BuildingClass;
class TechnoClass;
class TechnoTypeClass;
namespace GameExtensions::AirportExit {
bool Available();
void Configure(const YR_SidebarConfigV2&,const TechnoTypeClass&,YR_EntryExistsV1);
void Clear();
bool DistanceFromTarget(const TechnoTypeClass*,int& leptons);
// 0 = not handled, 1 = blocked/retry, 2 = released.
int Release(BuildingClass&,TechnoClass&);
}
