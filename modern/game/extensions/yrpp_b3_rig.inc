// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_mount.inc"
#include "unit.h"
namespace GameExtensions::Battle::Rig {
struct Offset { int x{},y{},z{},lateral{}; };
inline YR_BEventV1 Context(const TechnoClass& t,bool draw,int slot,const AbstractClass* aim) {
    auto e=Native(draw ? YR_B_MOUNT_DRAW : YR_B_ROTATION,0,t.House,&t,aim);
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.instance=t.Fetch_ID();
    auto& s=e.data.scene;
    s.type_name=t.TClass->Name();
    s.resource=slot;
    s.frame=t.BurstIndex;
    s.facing=t.PrimaryFacing.Current().As_Int()&65535;
    s.brightness=t.SecondaryFacing.Current().As_Int()&65535;
    s.flags=t.CurrentMission;
    return e;
}
inline int Read(YR_BEventV1& e,int kind,int lo,int hi,int value=0) {
    e.kind=kind;
    e.original=e.current=value;
    return Reduce(e,lo,hi);
}
inline int Layout(YR_BEventV1& e) {
    const int packed=Read(e,10,0,65535);
    const int count=packed&255, barrels=packed>>8;
    return count && count*(1+barrels)<=256 ? packed : 0;
}
inline int Picture(const UnitClass& t) {
    if (!Enabled(YR_B_MOUNT_DRAW) || !t.Class || !t.Class->IsTurretEquipped ||
        !t.IsActive || t.IsInLimbo) return 0;
    auto e=Context(t,true,t.CurrentWeaponNumber,t.TarCom);
    return Layout(e);
}
// Each component may call a different provider. Stop before the next
// one if the native draw was retired, even midway through one pivot.
template<class Current>
bool At(YR_BEventV1& e,int turret,int barrel,Offset& offset,Current&& current) {
    e.data.scene.layer=turret;
    e.data.scene.observer=barrel;
    offset.x=Read(e,12,-32767,32767);
    if (!current()) return false;
    offset.y=Read(e,13,-32767,32767);
    if (!current()) return false;
    offset.z=Read(e,14,-32767,32767);
    if (!current()) return false;
    offset.lateral=barrel<0 ? 0 : Read(e,15,-32767,32767);
    return barrel<0 || current();
}
inline Offset Muzzle(const TechnoClass& t,int slot) {
    if (!Enabled(YR_B_ROTATION) || t.Fetch_RTTI()!=RTTI_UNIT || !t.TClass ||
        !t.TClass->IsTurretEquipped || !t.IsActive || t.IsInLimbo) return {};
    auto e=Context(t,false,slot,t.TarCom);
    const int shape=Layout(e);
    if (!shape) return {};
    const int index=Read(e,11,0,65535,-1);
    const int turret=index&255,barrel=index>>8;
    if (index<0 || turret>=(shape&255) || (barrel && barrel>=(shape>>8))) return {};
    Offset offset;
    At(e,turret,(shape>>8) ? barrel : -1,offset,[] { return true; });
    return offset;
}
// Emit exactly the requested parts, all from the same unmodified hull.
// No pose shares a single-turret cache key. The native 3-part projection
// must be disabled before drawing the hull for an expanded layout.
template<class Matrix,class Submit,class Current>
void Draw(const UnitClass& t,int shape,bool hasBarrel,bool ahead,const Matrix& pivot,float scale,Submit submit,Current current) {
    auto e=Context(t,true,t.CurrentWeaponNumber,t.TarCom);
    const int barrels=hasBarrel ? shape>>8 : 0;
    const auto yaw=t.SecondaryFacing.Current().As_Radian32()-t.PrimaryFacing.Current().As_Radian32();
    for (int i=0;i<(shape&255);++i) {
        Offset offset;
        if (!At(e,i,-1,offset,current)) return;
        Matrix base=pivot;
        base.Translate(offset.x*scale,offset.y*scale,offset.z*scale);
        base.Rotate_Z(yaw);
        if (ahead) {
            submit(false,base);
            if (!current()) return;
        }
        for (int j=0;j<barrels;++j) {
            e.data.scene.observer=j;
            const int lateral=Read(e,15,-32767,32767);
            if (!current()) return;
            const int recoil=Read(e,16,-32767,32767);
            if (!current()) return;
            Matrix part=base;
            part.Translate(recoil*scale,lateral*scale,0.f);
            const auto center=part.Get_Translation();
            part.Translate(-center);
            part.Rotate_Y(-t.BarrelPitch.Current().As_Radian32());
            part.Translate(center);
            submit(true,part);
            if (!current()) return;
        }
        if (!ahead) {
            submit(false,base);
            if (!current()) return;
        }
    }
}
inline DirType Direction(const UnitClass& t,const AbstractClass* aim,DirType native,int kind) {
    if (!Enabled(YR_B_ROTATION) || !t.Class || !t.IsActive || t.IsInLimbo) return native;
    auto e=Context(t,false,t.CurrentWeaponNumber,aim);
    e.position={t.PositionCoord.X,t.PositionCoord.Y,t.PositionCoord.Z};
    e.data.scene.layer=t.LastFireBulletFrame;
    e.data.scene.observer=t.NavCom ? 1 : 0;
    return DirType(Read(e,kind,0,65535,native.As_Int()&65535));
}
}
