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
    char name[64]{},palette[64]{};
    int frame{};
    bool pcx{};
};
inline Art FromFile(const char* file,unsigned frame=0) noexcept {
    if (!file || frame>INT32_MAX) return {};
    Art art{};
    const size_t n=strnlen_s(file,sizeof(art.name));
    if (n<5 || n>=sizeof(art.name)) return {};
    // Copy just this borrowed basename before asking for another layer.
    std::memcpy(art.name,file,n);
    const auto* suffix=art.name+n-4;
    if (std::strpbrk(art.name,"/\\:*?\"<>|") || std::strchr(art.name,'.')!=suffix) return {};
    art.pcx=!_stricmp(suffix,".pcx");
    if (art.pcx ? frame!=0 : _stricmp(suffix,".shp")!=0) return {};
    art.frame=int(frame);
    return art;
}
inline Art Read(int layer,const HouseClass* owner,int type,int id,bool grey,bool locked) noexcept {
    if (!Enabled(YR_B_CAMEO)) return {};
    auto e=Native(YR_B_CAMEO,0,owner);
    e.kind=layer;
    e.instance=type;
    e.type_index=id;
    e.position={grey,locked,0};
    const auto r=Decide(e);
    if (r.value!=1 || !r.shape_file || r.count>INT32_MAX) return {};
    auto art=FromFile(r.shape_file,r.count);
    if (!*art.name) return {};
    if (r.palette_file && *r.palette_file) {
        const size_t bytes=strnlen_s(r.palette_file,sizeof(art.palette));
        if (bytes<5 || bytes>=sizeof(art.palette) || std::strpbrk(r.palette_file,"/\\:*?\"<>|") ||
            _stricmp(r.palette_file+bytes-4,".pal")) return {};
        std::memcpy(art.palette,r.palette_file,bytes);
    }
    return art;
}
}
