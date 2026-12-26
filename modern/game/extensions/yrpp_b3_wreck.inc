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
#include "houstype.h"
#include "game/engine_combat.h"
#include "side.h"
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
inline void Prepare(TechnoClass&,const WarheadTypeClass*,const TechnoClass*,const HouseClass*);
inline void Hit(TechnoClass& t,const WarheadTypeClass* wh,int damage) {
    if (!damage || !wh || !t.IsWreckage || !Enabled(YR_B_DELIVERY) || !t.TClass || !t.House) return;
    const YR::Common::Combat::Engine::Identity identity(&t);
    auto e=EventFor(t);e.data.scene.resource=wh->Fetch_ID();
    const bool activate=Query(e,22,0,0,1)!=0;
    if (activate && identity.Matches(&t)) t.IsWreckage=false;
}
inline TechnoTypeClass* Type(int kind,int index) {
    if (kind==YR_TECHNO_BUILDING)
        return unsigned(index)<unsigned(BuildingTypes.Count()) ? BuildingTypes[index] : nullptr;
    return Delivery::Mobile(kind,index);
}
inline bool Plan(YR_BEventV1& e,YR_PlacementV1& request,int& flags) {
    // Copy the provider's choice during lethal-hit preparation. The resulting
    // native plan is consumed only after source Limbo releases occupancy.
    const int kind=Query(e,12,-1,0,3);
    if (kind<0) return false;
    const int id=Query(e,13,-1,0,INT32_MAX);
    const auto* type=Type(kind,id);
    if (!type || type->MaxStrength<=0) return false;
    const int slot=Query(e,14,e.owner.slot,0,Houses.Count()-1);
    if (unsigned(slot)>=unsigned(Houses.Count()) || !Houses[slot]) return false;
    const int owner=Query(e,15,e.owner.id,0,INT32_MAX);
    if (Houses[slot]->Fetch_ID()!=owner) return false;
    const int hp=Query(e,16,type->MaxStrength,INT32_MIN,INT32_MAX);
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
inline void Prepare(TechnoClass& t,const WarheadTypeClass* wh,const TechnoClass* killer,const HouseClass* credit) {
    if (t.WreckPrepared || !Enabled(YR_B_DELIVERY) || !t.House || !t.TClass || t.IsInLimbo || t.Strength>0 ||
        !Map.Is_Valid(t.PositionCoord.As_Cell())) return;
    t.WreckPrepared=true;
    const YR::Common::Combat::Engine::Identity identity(&t);
    auto e=EventFor(t,killer);
    if (!e.actor.registration) return;
    auto& v=e.data.scene;
    v.resource=wh ? wh->Fetch_ID() : -1;
    v.layer=int(Map[t.PositionCoord].Land_Type());v.flags|=t.In_Air() ? 2 : 0;
    v.observer=credit ? credit->Fetch_ID() : killer && killer->House ? killer->House->Fetch_ID() : -1;
    const int n=Query(e,10,0,0,65536);
    if (!n) return;
    v.frame=n;v.palette=n>1 ? Random_Pick(0,n-1) : 0;
    Query(e,11,0,0,0);
    YR_PlacementV1 request{};int flags=0;
    if (!Plan(e,request,flags) || !identity.Matches(&t) || (t.IsWreckage && request.type.kind==e.actor.kind && request.type.index==e.type_index)) return;
    const int ownerMode=Query(e,21,0,0,6);
    if (ownerMode) {
        HouseClass* owner=nullptr;
        const auto civilian=SideClass::From_Name("Civilian");
        // Death-only scan: named/special owners have no native reverse house
        // index. At most the house slots, never a per-tick object traversal.
        for (int i=0;i<Houses.Count();++i) {
            auto* h=Houses[i];if (!h || !h->Class) continue;
            if ((ownerMode==1 && h->Fetch_ID()==v.observer) ||
                (ownerMode==4 && h->Class->Side==civilian) ||
                (ownerMode==5 && !_stricmp(h->Class->Name(),"Special")) ||
                (ownerMode==6 && !_stricmp(h->Class->Name(),"Neutral"))) {owner=h;request.owner.slot=i;break;}
        }
        if (!owner && ownerMode!=1) return;
        if (owner) request.owner.id=owner->Fetch_ID();
    }
    if (!identity.Matches(&t)) return;
    const auto& p=e.position;
    const int plan[]={request.type.kind,request.type.index,request.owner.slot,request.owner.id,
        request.strength,flags,p.x,p.y,p.z,v.facing,v.brightness,1};
    for (int i=0;i<12;++i) t.WreckPlan[i]=plan[i];
}
inline TechnoClass* Active(const YR_TechnoRefV1& key,const YR_PlacementV1& r) {
    // This internal operation also accepts a newly placed nonpositive-HP
    // wreck. Public readers deliberately reject such actors. Validate the
    // registration before borrowing it, including heap reuse during callbacks.
    if (!key.registration || key.generation!=r.type.generation || key.kind!=r.type.kind) return nullptr;
    const auto* node=TargetTracker.Find_Index(key.id);
    if (!node || node->Registration!=key.registration || !node->Data) return nullptr;
    auto* object=static_cast<ObjectClass*>(node->Data);
    if (!object->Is_Techno()) return nullptr;
    auto* p=static_cast<TechnoClass*>(object);
    const auto ref=Ref(p);
    if (ref.generation!=key.generation || ref.registration!=key.registration || ref.kind!=key.kind ||
        !p->IsActive || p->DestructionSettled || p->IsInLimbo || !p->House || p->House->Fetch_ID()!=r.owner.id ||
        !p->TClass || p->TClass->Fetch_Heap_ID()!=r.type.index) return nullptr;
    return p;
}
inline void Removed(TechnoClass& t) {
    if (!t.WreckPlan[11] || !Enabled(YR_B_DELIVERY) || !t.IsInLimbo || !t.House || !t.TClass ||
        (t.Strength>0 && !t.DestructionSettled && !t.IsSinking &&
         !(t.Fetch_RTTI()==RTTI_UNIT && static_cast<const UnitClass&>(t).DeathCounter>=0))) return;
    auto e=EventFor(t);
    if (!e.actor.registration) return;
    const auto* plan=t.WreckPlan;
    const Coord saved(plan[6],plan[7],plan[8]);const Cell cell=saved.As_Cell();
    if (!Map.Is_Valid(cell) || unsigned(plan[2])>=unsigned(Houses.Count()) ||
        !Houses[plan[2]] || Houses[plan[2]]->Fetch_ID()!=plan[3]) {t.WreckPlan[11]=0;return;}
    const Coord center(cell,0);
    const bool mobile=plan[0]!=YR_TECHNO_BUILDING;
    YR_PlacementV1 request{sizeof(request),unsigned(plan[9])>>8,{e.actor.generation,plan[0],plan[1]},
        {e.actor.generation,plan[2],plan[3]},{cell.X,cell.Y,e.data.scene.flags&1},
        mobile ? saved.X-center.X : 0,mobile ? saved.Y-center.Y : 0,plan[4]};
    const int flags=plan[5];e.position={plan[6],plan[7],plan[8]};
    e.data.scene.facing=plan[9];e.data.scene.brightness=plan[10];
    t.WreckPlan[11]=0; // consume before placement, including failure and re-entry
    const auto live=Ref(&t);
    if (!t.IsInLimbo || live.registration!=e.actor.registration || live.generation!=e.actor.generation ||
        !t.House || t.House->Fetch_ID()!=e.owner.id || !t.TClass || t.TClass->Fetch_Heap_ID()!=e.type_index) return;
    const auto* type=Type(request.type.kind,request.type.index);
    const bool motion=(flags&4) && t.Is_Foot() && type && request.type.kind!=YR_TECHNO_BUILDING;
    const YR::Common::Combat::Engine::Identity dying(&t);
    const auto pitch=t.PitchAngle,side=t.AngleRotatedSideways,forward=t.AngleRotatedForwards;
    // From here on, use only copied values and the new registration.
    e.data.scene.type_name=nullptr;
    YR_TechnoRefV1 key{};
    const int result=GameExtensions::Battle::PlaceWreck(request,&key);
    auto* fresh=result==1 ? Active(key,request) : nullptr;
    if (fresh) {
        if (mobile) fresh->Set_Coord(saved);
        fresh->PrimaryFacing.Set(DirType(e.data.scene.facing));
        fresh->SecondaryFacing.Set(DirType(e.data.scene.brightness));
        if (motion && fresh->Is_Foot() && dying.Matches(&t)) {
            auto& foot=static_cast<FootClass&>(*fresh);
            auto& old=static_cast<FootClass&>(t);
            if (foot.Locomotion && old.Locomotion) {
                const ILocomotionPtr oldMotion=old.Locomotion,newMotion=foot.Locomotion;
                old.Locomotion=newMotion;foot.Locomotion=oldMotion;
                if (FAILED(foot.Locomotion->Link_To_Object(&foot)) ||
                    FAILED(old.Locomotion->Link_To_Object(&old))) {
                    old.Locomotion=oldMotion;foot.Locomotion=newMotion;
                    old.Locomotion->Link_To_Object(&old);foot.Locomotion->Link_To_Object(&foot);
                }
                foot.PitchAngle=pitch;
                foot.AngleRotatedSideways=side;
                foot.AngleRotatedForwards=forward;
                foot.Locomotion->Stop_Moving();
            }
        }
        if ((flags&1) && (fresh=Active(key,request))) {fresh->IsWreckage=true;fresh->Deactivate();}
        if ((flags&2) && (fresh=Active(key,request)) && fresh->IsDown) fresh->Mark(MARK_UP);
        if (Active(key,request)) e.target=key;
    }
    e.data.scene.resource=result;
    e.data.scene.flags=flags;
    Query(e,18,0,0,0);
}
inline bool KeepInactive(const TechnoClass& t) {
    return t.IsWreckage && t.Deactivated && !t.IsInLimbo;
}
}
