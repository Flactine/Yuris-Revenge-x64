// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "render.h"
#include "rect.h"
#include "zgrad.hh"
class Matrix3D;
class Blitter;
class TechnoClass;

namespace YR::Glb {
// The legacy Draw_Voxel entry owns cloak, tint and extension decisions.
// Pass the extra pose/receiver only for the duration of that synchronous call.
struct RigidScope {
    inline static thread_local RigidScope* current{};
    RigidScope* previous=current;
    const TechnoClass* actor;
    ModelArt& asset;
    const Matrix3D* barrel{};
    Point2D receiver{0,0};
    int receiverZ{}, altitude{};
    bool cast{};
    Action action{};
    RigidScope(const TechnoClass* owner, ModelArt& art) : actor(owner),asset(art) { current=this; }
    ~RigidScope() { current=previous; }
    RigidScope(const RigidScope&)=delete;
};
Picture& Rigid(ModelArt&,const Matrix3D&,int,const Matrix3D* barrel=nullptr,bool cast=false,bool frozen=false,int fragment=-1,Action action={});
void Paint(ModelArt&, Bitmap&, Point2D, const Rect&, const Blitter*,int,ZGradientType,int,
           unsigned short tint=0,bool shrouded=false,int predator=0);
void Cast(ModelArt&, Picture&, Point2D, const Rect&,const Blitter*,int z,int altitude);
}
