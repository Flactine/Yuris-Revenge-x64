// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class FootClass;class TechnoClass;class HouseClass;class BuildingTypeClass;class Cell;class CRCEngine;
namespace GameExtensions::AIField {
struct DefenseMotion {int32_t x,y,frame,dx,dy,elapsed,valid;};
struct ReactiveState {int32_t frame,last_threat,under_attack_until,distance,site_cursor,anchor_x,anchor_y;};
void ObserveDefenseMotion(FootClass&);
void DefenseDamaged(TechnoClass&,TechnoClass*);
bool DefensePlacement(HouseClass&,const BuildingTypeClass&,Cell&);
}
