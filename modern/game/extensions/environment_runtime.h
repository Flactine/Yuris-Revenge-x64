// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "environment_policy.h"
class TechnoClass;
class UnitClass;
class BuildingClass;
class BuildingTypeClass;
class CellClass;
class FootClass;
class Cell;
class Coord;
#include "rect.h"
struct IStream;
namespace GameExtensions::Environment {
inline bool cones{},bound{},scheduled{},iceEnabled{};
struct LightPhase {
    bool finished,active;
    int64_t wake;
};
constexpr LightPhase Phase(int64_t now,int64_t start,int64_t end,int follow,int native) {
    if (now>=end || (follow && !(follow&native))) return {true,false,INT64_MAX};
    return now<start ? LightPhase{false,false,start} : LightPhase{false,true,end};
}
void EnterIce(const UnitClass&);
bool IsPlatform(const CellClass&);
void InvalidateWater();
bool PlatformRoute(const FootClass&,const Cell&,const Cell&,int zone);
bool UnderPlatform(const UnitClass&,const CellClass&);
inline bool paving{};
bool Pave(BuildingClass&);
void BindFoundation(const YR_SidebarConfigV2&,YR_EntryExistsV1,const BuildingTypeClass&);
void Begin(const YR_SidebarConfigV2&,YR_EntryExistsV1,YR_ListEntriesV1);
void Bind(const YR_SidebarConfigV2&,YR_EntryExistsV1,const char*,bool unit=false);
void Clear();
void Tick();
void Impact(const Coord&,const char*,int kind,int damage,int spread);
void Fired(const char* weapon);
void OverrideTint(int&,int&,int&,bool&);
void Draw(const TechnoClass&,const Rect&);
long Save(IStream*);
long Load(IStream*);
}
