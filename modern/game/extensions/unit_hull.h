// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <span>
class Cell;
class CellClass;
class UnitClass;
class FootClass;
class TechnoTypeClass;
class AbstractClass;

namespace GameExtensions::Hull {
struct Damage { bool enabled{},perCell{},all{}; };
Damage Hits(const UnitClass&);
std::span<const Cell> Shape(const TechnoTypeClass*,int facing);
UnitClass* At(const Cell&,bool deck,bool extensionsOnly=false);
void Remove(const UnitClass&);
void Place(UnitClass&);
bool Fits(const UnitClass&,const CellClass&,int facing,int height,const CellClass* from,bool check,bool deck);
bool Turn(const FootClass&,int facing);
bool Assist(const FootClass&);
bool CanAim(const UnitClass&,AbstractClass*);
void Overrun(UnitClass&);
}
