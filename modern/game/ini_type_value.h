// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ccini.h"
#include <charconv>
#include <cmath>
#include <limits>
#include <cstring>
#include <type_traits>

namespace YR::Config {
// A malformed local key must not hide a later map default. Only mark a
// property explicit after parsing its complete value at type binding time.
template<class T>
bool ReadValue(const CCINIClass& ini,const char* section,const char* key,T& value,
               T minimum={},T maximum={}) {
    char text[64];
    const int n=ini.Get_String(section,key,"",text,sizeof(text));
    if (n<=0 || n>=int(sizeof(text))-1) return false;
    if constexpr (std::is_same_v<T,bool>) {
        if (!_stricmp(text,"yes") || !_stricmp(text,"true") || !_stricmp(text,"on") ||
            !_stricmp(text,"y") || !_stricmp(text,"t") || !strcmp(text,"1")) value=true;
        else if (!_stricmp(text,"no") || !_stricmp(text,"false") || !_stricmp(text,"off") ||
            !_stricmp(text,"n") || !_stricmp(text,"f") || !strcmp(text,"0")) value=false;
        else return false;
    } else {
        T parsed{};
        const bool percent=std::is_floating_point_v<T> && text[n-1]=='%';
        const auto* end=text+n-int(percent);
        const auto result=std::from_chars(text+(text[0]=='+'),end,parsed);
        if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(parsed)) return false;
        if (percent) parsed/=100;
        if (parsed<minimum || parsed>maximum) return false;
        value=parsed;
    }
    return true;
}

// Animation overrides live in art, while the fallback is a rules/map key.
inline bool CellDrawer(const CCINIClass& layer,const CCINIClass& art,const char* section,bool previous) {
    bool value=previous;
    if (!ReadValue(art,section,"ShouldUseCellDrawer",value))
        ReadValue(layer,"AudioVisual","Anim.ShouldUseCellDrawer",value);
    return value;
}

// Parse in double precision before applying the native 0..255 scale. A
// malformed or negative map value must retain the effective rules value.
inline MPHType ReadSpeed(const CCINIClass& ini,const char* section,MPHType current) {
    double n{};
    if (!ReadValue(ini,section,"Speed",n,0.,(std::numeric_limits<double>::max)())) return current;
    if (n>=100.) return MPH_LIGHT_SPEED;
    return MPHType(int(n*256./100.));
}
}
