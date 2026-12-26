// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "animtype.h"
#include "game/ares_ui.h"
namespace GameExtensions::Battle::AirArt {
int AircraftLevel(int nativeLevel);
int JumpjetLight(const FootClass& unit,int nativeBrightness,int height,int extra,bool deploying=false);
// Only resolve a palette after the replacement image has been accepted.
// AresUI owns and invalidates the converter on theater changes.
inline ConvertClass* GatherPalette(const AnimTypeClass& animation,ConvertClass* native) {
    return animation.CustomPalette[0] ? AresUI::Palette(animation.CustomPalette,native) : native;
}
template<class Unit>
int Query(const Unit& u,const AbstractClass* target,int stage,int kind,int fallback,
          int low,int high,int resource=-1,int frame=0,int facing=0,int extra=0,int height=INT_MIN) {
    if (!Enabled(stage) || !u.IsActive || u.IsInLimbo || !u.Techno_Type_Class()) return fallback;
    const auto* t=u.Techno_Type_Class();
    auto e=Native(stage,fallback,u.House,&u,target);
    e.kind=kind;
    e.instance=u.Fetch_ID();
    e.type_index=t->Fetch_Heap_ID();
    const auto p=u.Center_Coord();
    e.position={p.X,p.Y,p.Z};
    auto& s=e.data.scene;
    s.type_name=t->Name();
    s.layer=u.Fetch_RTTI();
    s.brightness=height==INT_MIN ? u.HeightAGL : height;
    s.resource=resource;
    s.frame=frame;
    s.facing=facing;
    s.palette=extra;
    // AIR_DRAW brightness supplies explicit level height, bridge levels, level light and ground light.
    if (stage==YR_B_AIR_DRAW && kind==2 && resource>0) s.flags|=2;
    if constexpr (requires { u.TotalFramesWalked; }) {
        if (stage==YR_B_AIR_DRAW && (kind==3 || kind==4)) {
            s.observer=u.TotalFramesWalked;
            s.flags|=1;
        }
    }
    return Reduce(e,low,high);
}
template<class Unit>
const AnimTypeClass* Select(const Unit& u,const AbstractClass* controller,int kind,const AnimTypeClass* original,int warhead=-1) {
    const int index=Query(u,controller,YR_B_ATTACHED_ART,kind,-2,-1,AnimTypes.Count()-1,
        original ? original->Fetch_Heap_ID() : -1,warhead);
    if (index==-1) return nullptr;
    const auto* fx=unsigned(index)<unsigned(AnimTypes.Count()) ? AnimTypes[index] : nullptr;
    return fx && (fx->End>=0 || fx->Get_Image_Data()) ? fx : original;
}
template<class Unit>
int Draw(const Unit& u,int kind,int original,int resource=-1,int frame=0,int facing=0,int extra=0) {
    const int lo=kind==1 ? -128 : kind==2 ? 0 : kind==3 ? -1 : 0;
    const int hi=kind==1 ? 128 : kind==2 ? 4096 : kind==3 ? AnimTypes.Count()-1 : extra-1;
    return Query(u,nullptr,YR_B_AIR_DRAW,kind,original,lo,hi,resource,frame,facing,extra);
}
}
