// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class CCINIClass;
class CellClass;
class ObjectClass;
class TechnoClass;
class BuildingTypeClass;
namespace GameExtensions::RuleViews {
void PrepareTerrain(const CCINIClass& map);
bool PassableTerrain(const ObjectClass*);
bool CanCover(const ObjectClass*);
bool CoveredTile(const CellClass&,const TechnoClass* ignore,unsigned& flags,const BuildingTypeClass* building=nullptr);
struct BuildingEntry {
    const ObjectClass* previous;
    explicit BuildingEntry(const ObjectClass*);
    ~BuildingEntry();
};
void RemoveCovered(CellClass&,const ObjectClass* entering);
}
