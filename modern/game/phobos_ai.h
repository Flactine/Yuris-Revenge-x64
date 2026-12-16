// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class Coord;
class HouseClass;
class ScriptTypeClass;
namespace YR::AI {
bool Valid_Start_Position(Coord const &position);
HouseClass *Closest_Enemy(HouseClass const &owner);
bool Requires_Target_Reachability(ScriptTypeClass const *script);
}
