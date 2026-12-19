// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingClass;
class Cell;
class TechnoTypeClass;
class TechnoClass;
class FactoryClass;

namespace GameExtensions::LineJob {
bool Supports(const TechnoTypeClass& type);
FactoryClass*& Slot(TechnoClass& site,int lane);
FactoryClass* Slot(const TechnoClass& site,int lane);
bool Powered(const TechnoClass& site);
bool HasDock(BuildingClass& site,const TechnoTypeClass& type);
bool ReleasePlane(BuildingClass& site,TechnoClass& product);
bool NeedsNearby(const BuildingClass& site, const TechnoTypeClass& type);
bool ExitNearby(BuildingClass& site, TechnoClass& product,bool core=false,const Cell* reachable=nullptr);
FactoryClass* Progress(const TechnoClass& site,int index);
bool Restorable(const TechnoClass& site,int lane=0);
bool Start(TechnoClass& site, const TechnoTypeClass& type, double speed, bool bonus,int lane=0);
// True when a previous order vacated the slot. Payment and delivery have one owner.
bool Tick(TechnoClass& site,int lane=0);
void Cancel(TechnoClass& site, bool refund,int lane=0);
}
