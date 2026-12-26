// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class HouseClass;class BuildingClass;class UnitClass;class Cell;class CRCEngine;
namespace GameExtensions::AIField {
struct FrontlineState {
    uint64_t task;
    int32_t phase,enemy,origin_x,origin_y,goal_x,goal_y,preferred,vehicle,started,progress,retry,last_cell;
};
void FrontlineTick(HouseClass&);
bool ForwardActive(const HouseClass&);
Cell ForwardOrigin(const HouseClass&,const Cell& fallback);
bool ForwardSiteAllowed(const HouseClass&,const Cell&);
void ForwardSite(HouseClass&,const Cell&);
void ForwardStarted(UnitClass&);
void ForwardPlaced(BuildingClass&);
void ForwardCRC(const HouseClass&,CRCEngine&);
}
