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

namespace GameExtensions::Placing {
void Clear();
void Configure(CCINIClass* map);
bool Preview(const CellClass&, BuildingTypeClass&, HouseClass&);
bool Wait(HouseClass&, BuildingClass&, int order, const Cell&);
bool Waiting(const BuildingClass&);
void Cancel(const BuildingClass&);
bool PreserveCursor();
bool DeployPreview(const UnitClass&,const Cell&);
int DeployDelay(UnitClass&); // positive wait, zero native, negative abort
bool EndAuto(const MissionClass&);
int AIPlacement(BuildingClass&,const Cell&); // -1 native, 0 clear, 1 defer, 2 reject
int AIDelay(const MissionClass&);
void Tick(HouseClass&);
}
