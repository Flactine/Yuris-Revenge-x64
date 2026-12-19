// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingClass;
class TechnoClass;
class HouseClass;
class AbstractClass;
namespace GameExtensions::Garrison {
template<class Legal>
bool ExitCell(int x,int y,int width,int height,Legal legal,int& outX,int& outY)
{
    const auto tryCell=[&](int cx,int cy) {
        if (cx<0 || cy<0 || cx>=512 || cy>=512 || !legal(cx,cy)) return false;
        outX=cx; outY=cy; return true;
    };
    if (width<=0 || height<=0 || width>512 || height>512) return false;
    // Evacuation only: visit the foundation perimeter in native order;
    // no cached exit can account for member movement rules or new blockers.
    for (int cy=y+height;cy>=y-1;--cy) if (tryCell(x+width,cy)) return true;
    for (int cx=x+width-1;cx>=x-1;--cx) if (tryCell(cx,y+height)) return true;
    for (int cx=x;cx<x+width;++cx) if (tryCell(cx,y-1)) return true;
    for (int cy=y-1;cy<y+height;++cy) if (tryCell(x-1,cy)) return true;
    return false;
}
inline const TechnoClass* firing=nullptr;
bool Independent(const BuildingClass&);
bool Controls(const BuildingClass&,const HouseClass*);
bool Order(BuildingClass&,HouseClass*,int mission,AbstractClass* target);
void Mark(TechnoClass&,int target,unsigned deadline,int building);
}
