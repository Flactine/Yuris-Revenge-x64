// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include <cmath>
namespace GameExtensions::Battle::ArtView {
// Only the displayed type is sent. Never disclose the disguised unit,
// its registration, the actual owner or the draw surface.
inline ConvertClass* Palette(int kind,int type,const char* name,int brightness,ConvertClass* native) {
    if (!Enabled(YR_B_ART_LOCAL) || !name) return native;
    auto e=Native(YR_B_ART_LOCAL,0);
    e.kind=kind;
    e.type_index=type;
    e.data.scene.type_name=name;
    e.data.scene.brightness=brightness;
    const auto reply=Decide(e);
    return reply.value==1 ? SpritePalette(reply,native) : native;
}
template<class V>
V Direction(const V& original,bool* supplied=nullptr) {
    if (supplied) *supplied=false;
    if (!Enabled(YR_B_ART_LOCAL)) return original;
    // Providers supply a world-space direction, not a camera-space light.
    auto e=Native(YR_B_ART_LOCAL,0);
    e.kind=3;
    e.position={int(original.X*1000000),int(original.Y*1000000),int(original.Z*1000000)};
    if (!Reduce(e,0,1)) return original;
    auto axis=[&](int kind) {
        e.kind=kind;
        e.original=e.current=INT32_MIN;
        return Reduce(e,-1000000,1000000);
    };
    const int x=axis(4), y=axis(5), z=axis(6);
    if (x==INT32_MIN || y==INT32_MIN || z==INT32_MIN || !(x||y||z)) return original;
    if (supplied) *supplied=true;
    const double inv=1./std::sqrt(double(x)*x+double(y)*y+double(z)*z);
    return V(float(x*inv),float(y*inv),float(z*inv));
}
inline bool FixedVoxelLighting() {
    if (!Enabled(YR_B_ART_LOCAL)) return false;
    auto e=Native(YR_B_ART_LOCAL,0); e.kind=8;
    return Reduce(e,0,1)!=0;
}
inline int Stamp(bool placement,int type,const char* name,int x,int y,int part) {
    const unsigned stage=placement ? YR_B_SMUDGE_STAMP : YR_B_ART_LOCAL;
    if (!Enabled(stage)) return 0;
    auto e=Native(stage,0);
    e.kind=7;
    e.position={x,y,0};
    e.type_index=type;
    e.data.scene.type_name=name;
    e.data.scene.frame=part;
    // The provider owns the timestamp by cell and save generation. A
    // repeated placement, even of the same type, replaces the old stamp.
    const int code=Reduce(e,0,placement ? 0 : 11);
    return code>=5 && code<8 ? 0 : code;
}
}
