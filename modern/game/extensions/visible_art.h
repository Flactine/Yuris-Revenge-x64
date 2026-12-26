// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "selection_art.h"

namespace AresUI { bool AllowLocalArt(const char*,const char*); }
namespace GameExtensions::Battle::Marker {
inline ShapeFlags_Type LastPip(int packed,int index,int count) noexcept {
    if (index+1!=count) return SHAPE_NORMAL;
    switch (packed&3) {
    case 1: return SHAPE_TRANSLUCENT25;
    case 2: return SHAPE_TRANSLUCENT50;
    case 3: return SHAPE_TRANSLUCENT75;
    default: return SHAPE_NORMAL;
    }
}
int Bar(const TechnoClass&,int length,int original) noexcept;
inline int DecideBar(const TechnoClass& u,const HouseClass* house,int strength,int maximum,
    unsigned flags,int length,int original) noexcept {
    auto e=Native(YR_B_BAR_LOCAL,original,house,&u);
    e.kind=length ? YR_B_BAR_FILL : YR_B_BAR_SHOW;
    e.data.bar_local={strength,maximum,length,flags};
    return Reduce(e,length ? 0 : 1,length ? YR_BarFill(length,75) : 1);
}
// One actor on the draw stack, outside reflection and sprite batching.
// Bind only during the actual render. No retained actor or second layer walk.
struct ArtPass {
    const TechnoClass* actor;
    ArtPass* prior;
    int x,y;
    YR_BSelectionArtV1 selection{{sizeof(selection)}};
    YR_BVisibleArtV1& art=selection.base;
    static inline ArtPass* active{};
    ArtPass(const TechnoClass* t,int px,int py) noexcept : actor(t),prior(active),x(px),y(py) {
        if (actor) active=this;
    }
    ~ArtPass() noexcept;
    void include(int x0,int width,bool voxel) noexcept {
        if (width<=0 || x0>INT_MAX-width) return;
        if (!(art.flags&YR_B_ART_BOUNDS) || x0<art.left) art.left=x0;
        if (!(art.flags&YR_B_ART_BOUNDS) || x0+width>art.right) art.right=x0+width;
        art.flags|=YR_B_ART_BOUNDS|(voxel ? YR_B_ART_VOXEL : 0);
    }
};
inline bool Resource(const char (&name)[64],const char* suffix) noexcept {
    // Bound the entire untrusted basename before any asset-cache lookup.
    const auto* end=static_cast<const char*>(memchr(name,0,sizeof(name)));
    if (!end || end-name<5 || _stricmp(end-4,suffix)) return false;
    for (auto* c=name;c<end-4;++c)
        if (!((*c>='A' && *c<='Z') || (*c>='a' && *c<='z') ||
            (*c>='0' && *c<='9') || *c=='_' || *c=='-')) return false;
    return true;
}
}
