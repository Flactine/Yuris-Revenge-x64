// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class FootClass;
class UnitClass;
class HouseClass;
class TechnoClass;
namespace GameExtensions::AdvancedDrive {
inline constexpr int Forward=7,Reverse=8;
template<class Mission> bool Format(const Mission& m,int move) {
    return (m.IsPlanningEvent==Forward || m.IsPlanningEvent==Reverse) &&
        m.Mission==move && !m.Target.Is_Valid() && !m.Destination.Is_Valid() && !m.Follow.Is_Valid();
}
void Selection();
bool Order(TechnoClass&,HouseClass*,bool);
void Update(UnitClass&);
bool Backing(FootClass&,int);
bool Reversed(const FootClass&);
bool Tilts(const FootClass&);
int Speed(const FootClass&,int);
}
