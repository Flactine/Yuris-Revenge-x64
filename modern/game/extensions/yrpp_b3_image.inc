// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ccini.h"
#include "yrpp_b3_early.inc"
#include <cstring>
namespace GameExtensions::Battle::Image {
// Art section identity is immutable. Resolve just one basename on resource
// load, never recurse into an alias or persist a caller's stack buffer.
inline const char* Stem(const CCINIClass& art,const char* section,bool enabled,char (&name)[26]) {
    if (!enabled || !section || !*section) return section;
    const YR_SidebarConfigV2 cfg{"",const_cast<CCINIClass*>(&art),B3::ReadLayer<YR_INI_ART>,nullptr};
    YR_ImagePlanV1 p{};
    const bool replace=B3::CanReadLayer() && B3::Bind(YR_PLAN_IMAGE_NAME,cfg,section,p,0,true) &&
        B3::Text(p.name) && std::strlen(p.name)<=24 && !std::strpbrk(p.name,"./\\:*?\"<>|\r\n\t");
    if (replace) std::memcpy(name,p.name,sizeof(name));
    const int n=replace ? int(std::strlen(name)) : art.Get_String(section,"Image","",name,sizeof(name));
    // Validate the entire bounded name once before constructing a path.
    // Checking just a prefix could admit separators or a truncated alias.
    if (n<=0 || n>24 || !*name || std::strpbrk(name,"./\\:*?\"<>|\r\n\t") ||
        !_stricmp(name,section)) return section;
    return name;
}
template<class Has>
const char* Pair(const char* section,const char* stem,Has available) {
    if (!stem || stem==section) return section;
    return available(stem,".VXL") && available(stem,".HVA") ? stem : section;
}
}
