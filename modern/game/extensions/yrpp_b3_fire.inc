// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "yrpp_b3_policy.inc"
#include "infantry.h"
#include "unit.h"
#include "unittype.h"
#include "building.h"
#include "mission.hh"
#include "weapon.h"
#include "cell.h"
#include "loco.h"
#include "_map.h"
#include "scenario.h"
namespace GameExtensions::Battle::FireGeometry {
inline bool Moving(const AbstractClass* obj) {
    if (!obj || !obj->Is_Foot()) return false;
    const auto& f=*static_cast<const FootClass*>(obj);
    return f.Locomotion && f.Locomotion->Is_Really_Moving_Now();
}
inline YR_BEventV1 Prepare(unsigned stage,const TechnoClass& u,const WeaponTypeClass& w,
                           const AbstractClass* target,int kind,int original) {
    auto e=Native(stage,original,u.House,&u,target);
    e.kind=kind;
    e.instance=u.Fetch_ID();
    e.type_index=w.Fetch_ID();
    auto& s=e.data.scene;
    s.type_name=w.Name();
    s.frame=u.BurstIndex;
    s.layer=u.Fetch_RTTI();
    s.palette=2-u.Veterancy.Remaining_Levels();
    s.resource=w.Range;
    s.brightness=w.Burst;
    return e;
}
inline bool Muzzle(const TechnoClass& u,const WeaponTypeClass& w,int slot,int& x,int& y,int& z) {
    if (!Enabled(YR_B_MUZZLE)) return false;
    auto e=Prepare(YR_B_MUZZLE,u,w,u.TarCom,0,0);
    e.position={x,y,z};
    auto& s=e.data.scene;
    s.resource=slot;
    if (u.Fetch_RTTI()==RTTI_INFANTRY) {
        const auto& inf=static_cast<const InfantryClass&>(u);
        s.flags=(inf.IsProne ? 1 : 0)|(inf.IsDeployed() ? 2 : 0);
    }
    const int mode=Reduce(e,0,2);
    if (!mode) return false;
    auto axis=[&](int index,int value) {
        e.kind=index;
        e.original=e.current=value;
        return Reduce(e,-32767,32767);
    };
    x=axis(1,x);
    y=axis(2,y);
    z=axis(3,z);
    return mode==2;
}
inline int Reach(const TechnoClass& u,const WeaponTypeClass& w,const AbstractClass* target,int range) {
    if (!Enabled(YR_B_DISTANCE) || range<0) return range;
    auto e=Prepare(YR_B_DISTANCE,u,w,target,1,range);
    auto& s=e.data.scene;
    if (target) {
        const auto at=target->Center_Coord();
        e.position={at.X,at.Y,at.Z};
        s.flags=1|(Moving(&u) ? 2 : 0)|(u.Is_Foot() && Moving(target) ? 4 : 0)|
                (target->In_Air() ? 8 : 0);
    }
    const int base=Reduce(e,0,INT_MAX/2);
    if (!target) return base;
    e.kind=2;
    // Attack-only facts. Neither the path finder nor the base range sees
    // them. The provider also knows its outstanding PRE_FIRE timer.
    if (u.TClass && u.TClass->CloseRange) s.flags|=16;
    const int burst=w.Burst>0 && u.BurstIndex>0 ? u.BurstIndex%w.Burst : 0;
    if (burst) s.flags|=32;
    bool waiting=false;
    switch (u.Fetch_RTTI()) {
    case RTTI_UNIT: {
        const auto& v=static_cast<const UnitClass&>(u);
        const int sync=v.Class && burst<2 ? v.Class->FiringSyncFrame[burst] : -1;
        waiting=sync>=0 && v.FiringSyncDelay>=sync;
        break;
    }
    case RTTI_AIRCRAFT:
        // Mission_Attack local states FIRE_AT_TARGET..STRAFE_LAST_SHOT.
        waiting=u.CurrentMission==MISSION_ATTACK && u.Status>=4 && u.Status<=9;
        break;
    case RTTI_INFANTRY: waiting=static_cast<const InfantryClass&>(u).IsFiring; break;
    case RTTI_BUILDING: waiting=static_cast<const BuildingClass&>(u).DelayBeforeFiring>0; break;
    }
    if (waiting) s.flags|=64;
    e.original=e.current=base;
    return Reduce(e,0,INT_MAX/2);
}
inline bool Flat(const TechnoClass& u,const WeaponTypeClass& w,const AbstractClass& target,bool native) {
    if (!Enabled(YR_B_DISTANCE)) return native;
    auto e=Prepare(YR_B_DISTANCE,u,w,&target,3,native);
    return Reduce(e,0,1)!=0;
}
// Only a provider requesting a sample consumes synchronized randomness.
// A candidate is decoded and validated before any map access.
inline AbstractClass* Area(TechnoClass& u,const WeaponTypeClass& w,AbstractClass& target,int slot,bool* replaced=nullptr) {
    if (replaced) *replaced=false;
    if (!Enabled(YR_B_AREA_POINT)) return &Map[u.Center_Coord()];
    auto e=Prepare(YR_B_AREA_POINT,u,w,&target,1,-1);
    const Cell center=target.Center_Coord().As_Cell();
    e.position={center.X,center.Y,0};
    auto& s=e.data.scene;
    s.facing=slot;
    s.resource=u.Weapon_Range(slot);
    s.flags=u.IsOnBridge ? 1 : 0;
    const int mode=Reduce(e,-1,3);
    if (mode<0) return &Map[u.Center_Coord()];
    if (replaced) *replaced=true;
    if (!mode || !Map.Is_Valid(center)) return nullptr;
    if (mode==1) return &u;
    if (mode==2) return &Map[center];
    e.kind=2;
    e.original=e.current=0;
    const int n=Reduce(e,0,65536);
    const int order=n>0 ? B3::Aim(YR_AIM_AREA_ORDER,w.Name(),u.Fetch_ID(),Frame,0,0,0,2,0,n) : 0;
    // Only compatibility mode draws an index per attempt. Explicit ordered
    // policies visit the same bounded candidates without a cell vector.
    for (int i=0;i<n;++i) {
        e.kind=3;
        s.observer=i;
        s.brightness=order==1 ? i : order==2 ? n-1-i : Random_Pick(0,n-1);
        e.original=e.current=-1;
        const int packed=Reduce(e,-1,0x3fffffff);
        if (packed<0) continue;
        const int x=packed&32767,y=packed>>15;
        if (x>=MAP_CELL_W || y>=MAP_CELL_H) continue;
        const Cell candidate(x,y);
        if (!Map.Is_Valid(candidate)) continue;
        const int64_t dx=x-center.X,dy=y-center.Y;
        const int64_t radius=(int64_t(s.resource)+CELL_LEPTON-1)/CELL_LEPTON;
        if (s.resource<0 || dx*dx+dy*dy>radius*radius) continue;
        auto& tile=Map[candidate];
        e.kind=4;
        e.position={x,y,tile.GetLevel()};
        s.flags=(u.IsOnBridge ? 1 : 0)|(tile.IsUnderBridge ? 2 : 0);
        s.layer=int(tile.Land_Type());
        e.original=e.current=0;
        if (Reduce(e,0,1)) return &tile;
        e.position={center.X,center.Y,0};
        s.flags=u.IsOnBridge ? 1 : 0;
        s.layer=u.Fetch_RTTI();
    }
    return nullptr;
}
}
