// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingClass;
class FactoryClass;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class Cell;
namespace GameExtensions::Core {
bool Full(HouseClass&,const TechnoTypeClass&);
void Bind(FactoryClass&);
bool Fabricating(const FactoryClass&);
bool Advance(FactoryClass&);
bool Delivery(const FactoryClass&);
bool Launch(FactoryClass&,BuildingClass&,Cell);
void Tick(HouseClass&);
void Removed(const TechnoClass&);
void Forget(FactoryClass&);
void Clear();
void Restore(FactoryClass&);
void Reconnect(UnitClass&);
}
