// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <unordered_map>
class TechnoTypeClass;
class TechnoClass;
class Tactical;
class HouseClass;
namespace GameExtensions::SelectionVisuals {
struct XY { int x{},y{}; bool operator==(const XY&) const = default; };
struct Style {
    int show=-1,perRow=5,translucency{};
    bool primary=true;
    XY bottom,overlap,offset;
    std::string shape,picture,palette;
    bool operator==(const Style&) const = default;
};
struct Preferences {
    bool active{},permanent{},toggleable{},enabled=true,unified{},radar{};
    int schemes[4]{-1,-1,-1,-1};
    int ink[4]{0x00ff00,0xffff00,0xff0000,0xffffff};
    int terrain[3]{0xff7f00,0x5f7fcf,0x3f3f3f};
    Style defaults;
    std::unordered_map<const TechnoTypeClass*,Style> styles;
};
inline Preferences config;
int Relation(const HouseClass* owner,int viewer);
void DrawMembers(const TechnoClass& unit,Tactical& tactical,int x,int y);
void Toggle(bool colors);
}
