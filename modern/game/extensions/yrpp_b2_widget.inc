// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"

namespace GameExtensions::Battle::Widget {
constexpr bool Allowed(bool offline,bool planning,bool observer,bool active) noexcept {
    return offline && !planning && !observer && active;
}
constexpr int TargetMode(int slot,int count) noexcept {
    return slot>=0 && slot<count ? slot : -1;
}
inline YR_TechnoRefV1 Pick(const HouseClass* player,int x,int y,int button) noexcept {
    if (button!=1 || !Enabled(YR_B_WIDGET_PICK)) return {};
    auto e=Native(YR_B_WIDGET_PICK,0,player);
    e.position={x,y,0};
    e.kind=button;
    const auto result=Decide(e);
    return result.value==1 && result.count==1 ? result.target : YR_TechnoRefV1{};
}
void Release(int x,int y,int button) noexcept;
}
