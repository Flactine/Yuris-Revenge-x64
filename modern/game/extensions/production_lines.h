// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <span>
class HouseClass;
class BuildingClass;
class FactoryClass;
class TechnoTypeClass;
class TechnoClass;
class Tactical;
class Cell;
struct YR_CoreRouteV1;
namespace NativeSave { struct LineSnapshot; }
namespace GameExtensions::Lines {
struct Card { TechnoClass* producer; FactoryClass* factory; const TechnoTypeClass* product; int lane; };
std::span<const Card> Cards(HouseClass&);
void MergeCategoryProgress(HouseClass&,int (&stages)[6]);
struct Placement { TechnoClass* producer{}; FactoryClass* factory{}; };
bool ManagedBuilding(HouseClass&,int productObjectId);
Placement ReadyBuilding(HouseClass&,int productObjectId,bool retry=false);
void Placed(HouseClass&,int productObjectId);
int TrimWaiting(HouseClass&,const TechnoTypeClass&,int maximum);
bool HasOrder(HouseClass&,const TechnoTypeClass&);
void HideCards(TechnoClass&);
bool Capture(NativeSave::LineSnapshot&);
bool Restore(const NativeSave::LineSnapshot&);
bool Supported();
bool SelectedOnly(const TechnoTypeClass&);
bool Independent(const TechnoClass&);
int ProgressLane(const TechnoClass&,int position);
bool Replaces(const BuildingClass&,const TechnoTypeClass&);
bool NativeBuildingExit(const BuildingClass&,const TechnoTypeClass&);
BuildingClass* CoreExit(HouseClass&,BuildingClass*,const TechnoTypeClass&,Cell,const YR_CoreRouteV1* route=nullptr);
int ReservedPads(HouseClass&);
int CoreReservations(HouseClass&);
void Clear();
void Configure(const TechnoTypeClass&);
void Ready();
void Register(TechnoClass&);
void Remove(TechnoClass&);
void Tick(HouseClass&);
void Update(TechnoClass&);
enum class Action { Order, Pause, Cancel };
int SharedCommand(HouseClass&,const TechnoTypeClass&,Action,bool all=false);
int Command(HouseClass&,const TechnoTypeClass&,Action,bool all=false); // -1 native, 0 refused, 1 accepted
bool Available(HouseClass&,const TechnoTypeClass&);
int Count(HouseClass&,const TechnoTypeClass&);
int Reserved(HouseClass&,const TechnoTypeClass&,bool group=false);
FactoryClass* Current(HouseClass&,const TechnoTypeClass&);
TechnoClass* Selected(HouseClass&);
void SelectionChanged();
int SelectionKey(HouseClass&);
void DrawGroup(Tactical&);
const std::wstring& GroupDetails(HouseClass&,const TechnoTypeClass&);
void AddIcons(HouseClass&);
}
