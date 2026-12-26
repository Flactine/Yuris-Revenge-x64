// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ccini.h"
#include "geometry.h"
#include <charconv>
#include <initializer_list>
#include <string_view>

namespace GameExtensions::PipSpacing {
// Presentation state only. Rebound once with the rules/map generation and
// reset with the owning rule session, so draw calls perform no INI lookup.
inline Point2D generic(4,0);
inline Point2D structures(4,2);
inline void Reset() noexcept {generic=Point2D(4,0); structures=Point2D(4,2);}
inline bool Read(const CCINIClass* ini,const char* section,const char* key,Point2D& out) noexcept {
    if (!ini) return false;
    char buffer[128]{};
    const int count=ini->Get_String(section,key,"",buffer,sizeof(buffer));
    if (count<=0 || count>=int(sizeof(buffer)-1)) return false;
    std::string_view text(buffer);
    const auto trim=[](std::string_view value) {
        const auto first=value.find_first_not_of(" \t\r\n");
        if (first==value.npos) return std::string_view{};
        return value.substr(first,value.find_last_not_of(" \t\r\n")-first+1);
    };
    const auto comma=text.find(',');
    if (comma==text.npos || text.find(',',comma+1)!=text.npos) return false;
    auto x=trim(text.substr(0,comma)),y=trim(text.substr(comma+1));
    const auto integer=[](std::string_view value,int& result) {
        if (!value.empty() && value.front()=='+') value.remove_prefix(1);
        if (value.empty()) return false;
        const auto read=std::from_chars(value.data(),value.data()+value.size(),result);
        return read.ec==std::errc{} && read.ptr==value.data()+value.size();
    };
    int dx{},dy{};
    if (!integer(x,dx) || !integer(y,dy) || dx < -8192 || dx > 8192 || dy < -8192 || dy > 8192) return false;
    out=Point2D(dx,dy);return true;
}
inline void Bind(const CCINIClass* rules,const CCINIClass* map) noexcept {
    Reset();
    for (auto* ini : {rules,map}) {
        Read(ini,"AudioVisual","Pips.Generic.Size",generic);
        Read(ini,"AudioVisual","Pips.Generic.Buildings.Size",structures);
    }
}
inline Point2D Generic(bool building) noexcept {
    return building ? structures : generic;
}
}
