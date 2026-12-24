// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "_weapon.h"
#include "weapon.h"
#include "anim.h"
#include "animtype.h"
#include "globals.h"
#include "foot.h"
#include "techtype.h"
namespace GameExtensions::Battle::Pod {
// MOVE_TO runs before Unlimbo. A type and house are sufficient for
// initial policy, and the reference may be empty at this stage.
inline int Value(const FootClass& u,int kind,int original,int low,int high,bool flip=false) {
    if (!Enabled(YR_B_POD_RULE) || !u.Techno_Type_Class()) return original;
    auto e=Native(YR_B_POD_RULE,original,u.House,&u);
    const auto& type=*u.Techno_Type_Class();
    e.kind=kind;
    e.instance=u.Fetch_ID();
    e.type_index=type.Fetch_Heap_ID();
    auto& s=e.data.scene;
    s.type_name=type.Name();
    s.layer=u.Fetch_RTTI();
    s.flags=flip ? 1 : 0;
    s.frame=u.HeightAGL;
    return Reduce(e,low,high);
}
inline double Angle(const FootClass& u,double native) {
    const int value=Value(u,1,-1,1000,1570796);
    if (value>0) return double(value)/1000000.;
    return native>0. && native<=1.5707963267948966 ? native : 1.5707963267948966;
}
inline const WeaponTypeClass* Weapon(const FootClass& u,const WeaponTypeClass* original) {
    const int index=Value(u,10,-2,-1,Weapons.Count()-1);
    if (index==-1) return nullptr;
    const auto* w=unsigned(index)<unsigned(Weapons.Count()) ? Weapons[index] : nullptr;
    return w && w->WarheadPtr && w->Attack>=INT_MIN/2 && w->Attack<=INT_MAX/2 ? w : original;
}
inline void Effect(FootClass& u,int kind,const AnimTypeClass* original,const Coord& at,bool flip=false) {
    const int index=Value(u,kind,-2,-1,AnimTypes.Count()-1,flip);
    if (index==-1) return;
    const auto* fx=unsigned(index)<unsigned(AnimTypes.Count()) ? AnimTypes[index] : nullptr;
    if (!fx || (fx->End<0 && !fx->Get_Image_Data())) fx=original;
    if (!fx) return;
    auto* a=new AnimClass(fx,at);
    if (!a) return;
    if (a->IsInLimbo) { a->Release(); return; }
    if (kind==9 || index>=0) BindInvoker(*a,&u);
    if (kind==9 && Value(u,5,0,0,1) && u.IsActive && !u.IsInLimbo) a->Attach_To(&u);
}
}
