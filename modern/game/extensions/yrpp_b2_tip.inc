// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"
#include <cstring>
#include <cwchar>
namespace GameExtensions::Battle::Tip {
template<size_t N>
inline bool Append(wchar_t (&text)[N],const HouseClass* owner,int type,int index,bool selected,bool locked) noexcept {
    static_assert(sizeof(wchar_t)==sizeof(uint16_t));
    if (!Enabled(YR_B_TOOLTIP)) return false;
    auto e=Native(YR_B_TOOLTIP,0,owner);
    e.instance=type;
    e.type_index=index;
    e.position={selected,locked,0};
    const auto r=Decide(e);
    if (r.value!=1 || !r.tip_text || !r.count) return false;
    // Only measure this freshly formatted, terminated line on a valid reply.
    // A partial copy would split UTF-16 pairs and change the measured layout.
    size_t end=std::wcslen(text);
    if (end+size_t(end!=0)+r.count>=N) return false;
    if (end) text[end++]=L'\n';
    std::memcpy(text+end,r.tip_text,r.count*sizeof(wchar_t));
    text[end+r.count]=0;
    return true;
}
}
