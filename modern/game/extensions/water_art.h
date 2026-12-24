// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class LightConvertClass;
class IsoTileSet;
class BuildingClass;
class BuildingTypeClass;
class CellClass;
class Cell;
struct YR_SidebarConfigV2;
namespace GameExtensions::WaterArt {
inline bool active{};
constexpr int Slot(int x,int y,int w,int h) {
    if (w<2 || h<2) return 0;
    if (!y) return !x?8:x==w-1?2:1;
    if (y==h-1) return !x?6:x==w-1?4:5;
    return !x?7:x==w-1?3:0;
}
void Bind(const YR_SidebarConfigV2&,const BuildingTypeClass&);
void Prepare();
void Clear();
void Change(const BuildingClass&,Cell,bool);
const IsoTileSet* Lookup(const CellClass&,LightConvertClass*&);
}
