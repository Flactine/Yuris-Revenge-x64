// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <charconv>
#include <cmath>
#include <cstring>
#include "extension.h"
namespace GameExtensions {
struct UnitConfig {
    const YR_SidebarConfigV2& cfg;
    const char* name;
    char text[512]{};
    bool Read(const char* key) {
        text[0]=0;
        return cfg.read && (cfg.read(cfg.context,YR_INI_MAP,name,key,text,sizeof text)>0 ||
            cfg.read(cfg.context,YR_INI_RULES,name,key,text,sizeof text)>0);
    }
    bool Flag(const char* key,bool d) {
        if (Read(key)) {
            if (!_stricmp(text,"yes") || !_stricmp(text,"true") || !strcmp(text,"1")) return true;
            if (!_stricmp(text,"no") || !_stricmp(text,"false") || !strcmp(text,"0")) return false;
        }
        return d;
    }
    template<class T> T Number(const char* key,T d,T low,T high) {
        if (!Read(key)) return d;
        auto end=text+strlen(text);
        const bool pct=end>text && end[-1]=='%';
        if (pct) --end;
        T n{};
        auto result=std::from_chars(text,end,n);
        if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(double(n))) return d;
        if (pct) n/=100;
        return n<low?low:n>high?high:n;
    }
};
}
