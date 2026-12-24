// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_jam.inc"
namespace GameExtensions::Battle::Jamming {
inline YR_BPointV1 Sample(YR_BEventV1& e) noexcept {
    e.kind=YR_B_ECON_JAM_STEP;
    auto axis=[&](int i,int value) {
        e.instance=i;
        e.original=e.current=value;
        return Reduce(e);
    };
    return {axis(0,e.position.x),axis(1,e.position.y),axis(2,e.position.z)};
}
inline void Revoke(const HouseClass* owner,YR_TechnoRefV1 actor,int type,YR_BPointV1 last) noexcept {
    if (!actor.registration || !Enabled(YR_B_ECONOMY)) return;
    auto e=Native(YR_B_ECONOMY,0,owner);
    e.actor=actor;
    e.kind=YR_B_ECON_JAM_STEP;
    e.type_index=type;
    e.position=last;
    e.instance=-1;
    Reduce(e);
}
}
