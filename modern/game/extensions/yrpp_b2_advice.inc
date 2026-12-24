// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"

namespace GameExtensions::Battle::Advice {
inline int Policy(int kind,const HouseClass* owner,int type=-1,int instance=-1,
                  const AbstractClass* actor=nullptr,const AbstractClass* target=nullptr) noexcept {
    const bool automatic=kind==YR_B_ECON_AUTO_REPAIR;
    const bool drop=kind==YR_B_ECON_DROP_NODE;
    if (drop && !owner) return 0;
    const int fallback=automatic ? -1 : (drop ? 0 : 1);
    if (!Enabled(YR_B_ECONOMY)) return fallback;
    auto e=Native(YR_B_ECONOMY,fallback,owner,actor,target);
    e.kind=kind;
    e.type_index=type;
    e.instance=instance;
    return Reduce(e,automatic ? -1 : 0,1);
}
template<class Unit>
int Actor(int kind,const Unit& unit,const AbstractClass* target=nullptr) noexcept {
    if (!Enabled(YR_B_ECONOMY) || !unit.House)
        return kind==YR_B_ECON_AUTO_REPAIR ? -1 : 1;
    const auto* type=unit.Techno_Type_Class();
    return Policy(kind,unit.House,type ? type->Fetch_Heap_ID() : -1,
                  type ? type->Fetch_RTTI() : -1,&unit,target);
}
inline int RepairState(const HouseClass* owner) noexcept {
    if (!owner || !Enabled(YR_B_UI_OPTION)) return -1;
    auto e=Native(YR_B_UI_OPTION,-1,owner);
    e.kind=YR_B_UI_REPAIR_ON;
    return Reduce(e,-1,1);
}
template<class Submit>
bool Toggle(int state,Submit submit) noexcept {
    return unsigned(state)<=1 && submit(YR_B_INPUT_REPAIR,0);
}
}
