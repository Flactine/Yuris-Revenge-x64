// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_delivery.inc"
#include "yrpp_a_actions_api.h"
#include "builtype.h"
#include "foot.h"
#include "unit.h"
#include "loco.h"
#include "warhead.h"
#include "cell.h"
#include "_map.h"
#include "ccrand.h"
namespace GameExtensions::Battle::Wreck {
inline int Query(YR_BEventV1& e,int kind,int value,int lo,int hi) {
    e.kind=kind;
    e.original=e.current=value;
    return Reduce(e,lo,hi);
}
inline YR_BEventV1 EventFor(const TechnoClass& t,const TechnoClass* killer=nullptr) {
    auto e=Native(YR_B_DELIVERY,0,t.House,&t,killer);
    e.instance=t.Fetch_ID();
    e.type_index=t.TClass->Fetch_Heap_ID();
    const auto& p=t.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    auto& s=e.data.scene;
    s.type_name=t.TClass->Name();
    s.facing=t.PrimaryFacing.Current().As_Int()&65535;
    s.brightness=t.SecondaryFacing.Current().As_Int()&65535;
    s.flags=t.IsOnBridge ? 1 : 0;
    return e;
}
inline void Prepare(const TechnoClass& t,const WarheadTypeClass* wh,const TechnoClass* killer,const HouseClass* credit) {
    if (!Enabled(YR_B_DELIVERY) || !t.House || !t.TClass || t.IsInLimbo || t.Strength>0 ||
        !Map.Is_Valid(t.PositionCoord.As_Cell())) return;
    auto e=EventFor(t,killer);
    if (!e.actor.registration) return;
    auto& s=e.data.scene;
    s.resource=wh ? wh->Fetch_ID() : -1;
    s.layer=int(Map[t.PositionCoord].Land_Type());
    s.flags|=t.In_Air() ? 2 : 0;
    s.observer=credit ? credit->Fetch_ID() : killer && killer->House ? killer->House->Fetch_ID() : -1;
    // The provider ignores repeat notifications using the dying reference.
    const int n=Query(e,10,0,0,65536);
    if (!n) return;
    s.frame=n;
    s.palette=n>1 ? Random_Pick(0,n-1) : 0;
    Query(e,11,0,0,0);
}
inline TechnoTypeClass* Type(int kind,int index) {
    if (kind==YR_TECHNO_BUILDING)
        return unsigned(index)<unsigned(BuildingTypes.Count()) ? BuildingTypes[index] : nullptr;
    return Delivery::Mobile(kind,index);
}
inline bool Plan(YR_BEventV1& e,YR_PlacementV1& request,int& flags) {
    // 12 consumes exactly one prepared death, including rejected placements.
    // Ordinary board/unboard and capture have no prepared death to consume.
    const int kind=Query(e,12,-1,0,3);
    if (kind<0) return false;
    const int id=Query(e,13,-1,0,INT32_MAX);
    const auto* type=Type(kind,id);
    if (!type || type->MaxStrength<=0) return false;
    const int slot=Query(e,14,e.owner.slot,0,Houses.Count()-1);
    if (unsigned(slot)>=unsigned(Houses.Count()) || !Houses[slot]) return false;
    const int owner=Query(e,15,e.owner.id,0,INT32_MAX);
    if (Houses[slot]->Fetch_ID()!=owner) return false;
    const int hp=Query(e,16,-1,1,type->MaxStrength);
    if (hp<=0) return false;
    flags=Query(e,17,0,0,7);
    const Coord pos(e.position.x,e.position.y,e.position.z);
    const Cell cell=pos.As_Cell();
    if (!Map.Is_Valid(cell)) return false;
    const Coord center(cell,0);
    const auto generation=e.actor.generation;
    const bool mobile=kind!=YR_TECHNO_BUILDING;
    request={sizeof(request),unsigned(e.data.scene.facing)>>8,{generation,kind,id},
        {generation,slot,owner},{cell.X,cell.Y,e.data.scene.flags&1},
        mobile ? pos.X-center.X : 0,mobile ? pos.Y-center.Y : 0,hp};
    return true;
}
inline TechnoClass* Active(const YR_TechnoRefV1& key,const YR_PlacementV1& r) {
    const TechnoClass* p=nullptr;
    YR_TechnoSnapshotV1 snap{};
    if (key.kind!=r.type.kind || TechnoRefs::ResolveRef(&key,r.type.index,p,&snap)!=YR_TECHNO_OK ||
        snap.owner_id!=r.owner.id) return nullptr;
    return const_cast<TechnoClass*>(p);
}
inline void Removed(const TechnoClass& t) {
    if (!Enabled(YR_B_DELIVERY) || !t.IsInLimbo || !t.House || !t.TClass ||
        (t.Strength>0 && !t.DestructionSettled && !t.IsSinking &&
         !(t.Fetch_RTTI()==RTTI_UNIT && static_cast<const UnitClass&>(t).DeathCounter>=0))) return;
    auto e=EventFor(t);
    if (!e.actor.registration) return;
    YR_PlacementV1 request{};
    int flags=0;
    if (!Plan(e,request,flags)) return;
    const auto live=Ref(&t);
    if (!t.IsInLimbo || live.registration!=e.actor.registration || live.generation!=e.actor.generation ||
        !t.House || t.House->Fetch_ID()!=e.owner.id || !t.TClass || t.TClass->Fetch_Heap_ID()!=e.type_index) return;
    const auto* type=Type(request.type.kind,request.type.index);
    const bool motion=(flags&4) && t.Is_Foot() && type && request.type.kind!=YR_TECHNO_BUILDING &&
        t.TClass->Locomotor==type->Locomotor;
    const auto pitch=t.PitchAngle,side=t.AngleRotatedSideways,forward=t.AngleRotatedForwards;
    // From here on, use only copied values and the new registration.
    e.data.scene.type_name=nullptr;
    YR_TechnoRefV1 key{};
    const int result=GameExtensions::Battle::PlaceWreck(request,&key);
    auto* fresh=result==1 ? Active(key,request) : nullptr;
    if (fresh) {
        fresh->PrimaryFacing.Set(DirType(e.data.scene.facing));
        fresh->SecondaryFacing.Set(DirType(e.data.scene.brightness));
        if (motion && fresh->Is_Foot()) {
            auto& foot=static_cast<FootClass&>(*fresh);
            if (foot.Locomotion) {
                foot.PitchAngle=pitch;
                foot.AngleRotatedSideways=side;
                foot.AngleRotatedForwards=forward;
                foot.Locomotion->Stop_Moving();
            }
        }
        if ((flags&1) && (fresh=Active(key,request))) fresh->Deactivate();
        if ((flags&2) && (fresh=Active(key,request)) && fresh->IsDown) fresh->Mark(MARK_UP);
        if (Active(key,request)) e.target=key;
    }
    e.data.scene.resource=result;
    e.data.scene.flags=flags;
    Query(e,18,0,0,0);
}
inline bool KeepInactive(const TechnoClass& t) {
    if (!t.Deactivated || !Enabled(YR_B_DELIVERY) || !t.TClass || !t.House || t.IsInLimbo) return false;
    auto e=EventFor(t);
    return e.actor.registration && Query(e,19,0,0,1)!=0;
}
}
