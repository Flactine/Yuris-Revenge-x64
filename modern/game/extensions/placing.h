// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class MissionClass;
class UnitClass;
class BuildingClass;
class BuildingTypeClass;
class Cell;
class CellClass;
class HouseClass;
class CCINIClass;
class TechnoTypeClass;
struct YR_SidebarConfigV2;

namespace GameExtensions::Placing {
struct Visual {
    int x{},y{},z{},anim{-1};
    char shape[128]{},palette[128]{};
};
void BindVisual(const YR_SidebarConfigV2&,const TechnoTypeClass&);
const Visual* Style(const TechnoTypeClass*);
void Clear();
void Configure(CCINIClass* map);
bool Preview(const CellClass&, BuildingTypeClass&, HouseClass&);
bool Wait(HouseClass&, BuildingClass&, int order, const Cell&);
bool Waiting(const BuildingClass&);
void Cancel(const BuildingClass&);
bool PreserveCursor();
bool DeployPreview(const UnitClass&,const Cell&);
BuildingTypeClass* Deployment(const UnitClass&,const Cell& center);
bool ScriptDeploy(UnitClass&);
int DeployDelay(UnitClass&); // positive wait, zero native, negative abort
bool EndAuto(const MissionClass&);
int AIPlacement(BuildingClass&,const Cell&); // -1 native, 0 clear, 1 defer, 2 reject
int AIDelay(const MissionClass&);
void Tick(HouseClass&);
}
