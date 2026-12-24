// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_advice.inc"
namespace GameExtensions::Battle::Rally {
inline int Index(int kind,const HouseClass* owner,int count) noexcept {
    if (count<=0 || !Enabled(YR_B_ECONOMY)) return -1;
    auto e=Native(YR_B_ECONOMY,-1,owner);
    e.kind=kind;
    e.instance=count;
    return Reduce(e,-1,count-1);
}
inline bool Keep(const HouseClass* house,const AbstractClass* yard) noexcept {
    if (!Enabled(YR_B_ECONOMY)) return false;
    auto e=Native(YR_B_ECONOMY,0,house,yard);
    e.kind=YR_B_ECON_KEEP_CENTER;
    return Reduce(e,0,1)==1;
}
inline bool Close(const HouseClass* house,const AbstractClass* member,
                  int team,int x,int y,int stray,bool move) noexcept {
    if (stray<=0 || !Enabled(YR_B_ECONOMY)) return false;
    auto e=Native(YR_B_ECONOMY,0,house,member);
    e.kind=YR_B_ECON_STRAY;
    e.instance=team;
    e.position={x,y,move};
    e.type_index=stray;
    return Reduce(e,0,1)==1;
}
constexpr bool Deploy(int yards,bool automatic,int reserved,int id) noexcept {
    return !yards || (automatic && (!reserved || reserved!=id));
}
template<class Owner>
void Update(Owner& h) {
    if (!Enabled(YR_B_ECONOMY) || h.IsDefeated || h.Is_Player_Control() || !h.IsStarted ||
        h.ConYards.Count()<2) return;
    const int index=Index(YR_B_ECON_CENTER,&h,h.ConYards.Count());
    if (index<0 || index>=h.ConYards.Count()) return;
    const auto* yard=h.ConYards[index];
    if (!yard || yard->House!=&h || !yard->IsActive || yard->IsInLimbo || yard->Strength<=0 ||
        !yard->ActuallyPlacedOnMap || !yard->Class || !yard->Class->IsConstructionYard) return;
    h.Set_Base_Spawn_Cell(yard->PositionCell);
    h.Base.PlacementCenter=yard->PositionCell;
}
}
