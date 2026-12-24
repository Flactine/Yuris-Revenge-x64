// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
namespace GameExtensions::Battle::Labels {
inline bool Route(const wchar_t* text,int duration,int scheme,bool locked) noexcept {
    static_assert(sizeof(wchar_t)==sizeof(uint16_t));
    if (!text || !*text || !Enabled(YR_B_UI_OPTION)) return false;
    auto e=Native(YR_B_UI_OPTION,0);
    e.kind=YR_B_UI_TEXT;
    e.data.ui_text={reinterpret_cast<const uint16_t*>(text),duration,scheme,locked};
    return Reduce(e,0,1)==1;
}
inline bool Pointer(int x,int y,int delta) noexcept {
    if (!Enabled(YR_B_UI_OPTION) || delta< -1 || delta>1) return false;
    auto e=Native(YR_B_UI_OPTION,0);
    e.kind=delta ? YR_B_UI_WHEEL : YR_B_UI_HOVER;
    e.instance=delta;
    e.position={x,y,0};
    return Reduce(e,0,1)==1 && delta!=0;
}
inline int Scheme(int id,int count) noexcept {
    if (!Enabled(YR_B_UI_OPTION) || id<0 || count<=0) return -1;
    auto e=Native(YR_B_UI_OPTION,-1);
    e.kind=YR_B_UI_SCHEME;
    e.instance=id;
    e.type_index=count;
    return Reduce(e,-1,count-1);
}
}
