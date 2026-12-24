// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"
#include <cstring>
namespace GameExtensions::Battle::Cameo {
inline bool IsLockedCard(const HouseClass* house,int type,int id) noexcept {
    if (!house || id<0 || !Enabled(YR_B_UI_OPTION)) return false;
    auto e=Native(YR_B_UI_OPTION,0,house);
    e.kind=YR_B_UI_LOCKED;
    e.instance=type;
    e.type_index=id;
    return Reduce(e,0,1)==1;
}
struct Art {
    char name[64]{};
    int frame{};
    bool pcx{};
};
inline Art Read(int layer,const HouseClass* owner,int type,int id,bool grey,bool locked) noexcept {
    if (!Enabled(YR_B_CAMEO)) return {};
    auto e=Native(YR_B_CAMEO,0,owner);
    e.kind=layer;
    e.instance=type;
    e.type_index=id;
    e.position={grey,locked,0};
    const auto r=Decide(e);
    if (r.value!=1 || !r.shape_file || r.count>INT32_MAX) return {};
    Art art{};
    const size_t n=strnlen_s(r.shape_file,sizeof(art.name));
    if (n<5 || n>=sizeof(art.name)) return {};
    // Copy just this borrowed basename before asking for another layer.
    std::memcpy(art.name,r.shape_file,n);
    const auto* suffix=art.name+n-4;
    if (std::strpbrk(art.name,"/\\:*?\"<>|") || std::strchr(art.name,'.')!=suffix) return {};
    art.pcx=!_stricmp(suffix,".pcx");
    if (art.pcx ? r.count!=0 : _stricmp(suffix,".shp")!=0) return {};
    art.frame=int(r.count);
    return art;
}
}
