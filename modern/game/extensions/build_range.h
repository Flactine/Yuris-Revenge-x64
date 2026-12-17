// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingTypeClass;
class HouseClass;
class TechnoClass;
namespace GameExtensions::BuildRange {
bool TrackUnits();
bool TrackBuildings();
void Register(TechnoClass&);
void Remove(TechnoClass&);
unsigned Policy(const HouseClass* owner,const BuildingTypeClass* target);
bool Unlimited(const HouseClass* owner,const BuildingTypeClass* target);
enum class Decision { Native, Allow, Deny };
Decision Proximity(const HouseClass& owner,const BuildingTypeClass& target,int x,int y);
}
