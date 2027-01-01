// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vector>
#include "../ecs/range_view.h"
class BuildingTypeClass;
class HouseClass;
class Cell;
class TechnoClass;
namespace GameExtensions::BuildRange {
bool TrackUnits();
bool TrackBuildings();
void Register(TechnoClass&);
void Remove(TechnoClass&);
unsigned Policy(const HouseClass* owner,const BuildingTypeClass* target);
bool Unlimited(const HouseClass* owner,const BuildingTypeClass* target);
// Temporary display data. No stored world references.
struct Coverage {
    enum State : unsigned char { Outside, Legal, Blocked, Occupied };
    struct Values { int allow{},deny{}; };
    int x{},y{},w{},h{};
    std::vector<Values> cells;
    Values& at(int col,int row) { return cells[(row-y)*w+col-x]; }
    bool contains(int col,int row) const { return unsigned(col-x)<unsigned(w) && unsigned(row-y)<unsigned(h); }
    void mark(int col,int row,int radius,bool veto);
    void classify(const Cell* footprint,std::vector<unsigned char>& tiles) const;
};
struct DisplayLayer {
    int type=-1,owner=-1,updated{},x{},y{},w{},h{};
    std::vector<unsigned char> tiles;
    std::vector<YR::ECS::RangeTile> visible;
    std::size_t boundaries{};
    YR::ECS::RangeAudience audience{};
    void Outline(const Coverage& bounds);
};
const DisplayLayer& Preview(HouseClass& owner, BuildingTypeClass& target, int x, int y, int w, int h,
    int refresh, YR::ECS::RangeAudience audience);
void Project(Coverage&,const HouseClass&,const BuildingTypeClass&,int x,int y,int w,int h);
bool Direct(int x,int y);
void PrepareGrid(const HouseClass&,const BuildingTypeClass&,int x,int y);
enum class Decision { Native, Allow, Deny };
Decision Proximity(const HouseClass& owner,const BuildingTypeClass& target,int x,int y);
}
