// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "globals.h"
#include "techno.h"
#include "techtype.h"
#include "unittype.h"
namespace GameExtensions::Battle::Mount {
inline int Choice(const TechnoClass& u,bool local,int kind,int original,int low,int high,int extra=-1) {
    const unsigned stage=local ? YR_B_MOUNT_DRAW : YR_B_ROTATION;
    if (!Enabled(stage) || !u.IsActive || u.IsInLimbo || !u.Techno_Type_Class()) return original;
    const auto* t=u.Techno_Type_Class();
    auto e=Native(stage,original,u.House,&u,u.TarCom);
    e.kind=kind;
    e.instance=u.Fetch_ID();
    e.type_index=t->Fetch_Heap_ID();
    auto& s=e.data.scene;
    s.type_name=t->Name();
    s.frame=u.CurrentWeaponNumber;
    s.resource=u.CurrentTurretNumber;
    s.facing=u.PrimaryFacing.Current().As_Int()&65535;
    s.brightness=u.SecondaryFacing.Current().As_Int()&65535;
    s.layer=extra;
    s.flags=(u.TarCom ? 1 : 0)|(t->IsTurretEquipped ? 2 : 0)|(t->TurretSpins ? 4 : 0);
    return Reduce(e,low,high);
}
inline const char* Group(const TechnoClass& u,const char* native) {
    if (u.Fetch_RTTI()!=RTTI_UNIT) return native;
    const int index=Choice(u,true,3,-1,0,UnitTypes.Count()-1);
    return unsigned(index)<unsigned(UnitTypes.Count()) && UnitTypes[index] ?
        UnitTypes[index]->Selection_Group() : native;
}
inline int Model(const TechnoClass& u,const UnitTypeClass& art,int native) {
    if (u.Techno_Type_Class()!=&art || art.ChargerCount<=0) return native;
    const int index=Choice(u,true,2,native,0,art.ChargerCount-1,art.ChargerCount);
    if (index==native || unsigned(index)>=unsigned(art.ChargerCount)) return native;
    const auto& model=art.ChargerTurrets[index];
    return model.VoxLib && model.MotLib ? index : native;
}
inline DirType Direction(const TechnoClass& u,DirType original,int kind) {
    const int raw=original.As_Int()&65535;
    return DirType(Choice(u,false,kind,raw,0,65535));
}
}
