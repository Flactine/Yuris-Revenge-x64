// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "yrpp_a_refs.h"
#include "techno.h"
#include "techtype.h"
#include "ccrand.h"
#include "weapon.h"
#include "anim.h"
#include "animtype.h"
#include "globals.h"
#include "_map.h"
#include "map.h"
namespace GameExtensions::Battle::PreFire {
// The provider owns timing and save/restore through the module reference
// service. This scope only identifies a launch already checked by Firing_AI.
struct Launch {
    const TechnoClass* actor;
    const AbstractClass* target;
    int slot,shot;
    const Launch* previous;
    static inline thread_local const Launch* current=nullptr;
    Launch(const TechnoClass& t,int index)
        : actor(&t),target(t.TarCom),slot(index),shot(t.BurstIndex),previous(current) { current=this; }
    Launch(const Launch&)=delete;
    ~Launch() { current=previous; }
    static bool Checked(const TechnoClass& u,const AbstractClass* aim,int index) {
        return current && current->actor==&u && current->target==aim &&
            current->slot==index && current->shot==u.BurstIndex;
    }
};
inline int Ask(YR_BEventV1& e,int kind,int value,int lo,int hi) {
    e.kind=kind;
    e.original=e.current=value;
    return Reduce(e,lo,hi);
}
inline void Serial(YR_BEventV1& e,const YR_ObjectRefV1& key) {
    auto& s=e.data.scene;
    s.palette=int32_t(key.registration);
    s.brightness=int32_t(key.registration>>32);
    s.layer=int32_t(key.generation);
    s.observer=int32_t(key.generation>>32);
}
inline void ReleaseOwned(TechnoClass& u,YR_BEventV1& e,int id) {
    YR_ObjectRefV1 key{};
    if (id<=0 || !References::Find(YR_REF_ANIM,id,&key)) return;
    auto* a=static_cast<const AnimClass*>(References::Resolve(key));
    if (!a || a->IsInLimbo || a->TimeToDie || a->OwnerObject!=&u || a->AnimationInvoker!=&u) return;
    // Provider must confirm the complete current handle against the one
    // obtained on creation (or rebound from the save), not just the ID.
    e.instance=id;
    Serial(e,key);
    if (Ask(e,9,0,0,1) && References::Resolve(key)==a)
        const_cast<AnimClass*>(a)->Delete_Me();
}
inline void Retarget(TechnoClass& u) {
    if (!Enabled(YR_B_PRE_FIRE)) return;
    auto e=Native(YR_B_PRE_FIRE,0,u.House,&u,u.TarCom);
    e.instance=u.Fetch_ID();
    ReleaseOwned(u,e,Ask(e,3,0,0,INT_MAX));
}
inline int Gate(TechnoClass& u,AbstractClass* target,int slot,int stage) {
    if (!Enabled(YR_B_PRE_FIRE) || !target || !u.House || !u.IsActive || u.IsInLimbo ||
        unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return 0;
    const auto* data=u.Get_Class_Weapon_Data(slot);
    const auto* w=data ? data->Weapon : nullptr;
    if (!w) return 0;
    auto e=Native(YR_B_PRE_FIRE,0,u.House,&u,target);
    if (!e.actor.registration || (target->Is_Techno() && !e.target.registration)) return 0;
    e.instance=u.Fetch_ID();
    e.type_index=w->Fetch_ID();
    const auto p=target->Center_Coord();
    e.position={p.X,p.Y,p.Z};
    auto& s=e.data.scene;
    s.type_name=w->Name();
    s.frame=u.BurstIndex;
    s.resource=slot;
    s.layer=u.Fetch_RTTI();
    s.flags=(u.Transporter ? 1 : 0)|(u.InOpenToppedTransport ? 2 : 0);
    s.facing=u.PrimaryFacing.Current().As_Int()&65535;
    s.brightness=u.Turret_Facing().As_Int()&65535;
    s.observer=stage;
    const int decision=Ask(e,1,0,0,4);
    if (!decision) return 0;
    if (decision==3) {
        ReleaseOwned(u,e,Ask(e,2,0,0,INT_MAX));
        return 0;
    }
    if (decision==4) {
        const int span=Ask(e,4,0,0,INT_MAX/2);
        if (span>0) {
            s.palette=Random_Pick(0,span);
            Ask(e,5,0,0,0);
        }
        const int id=Ask(e,6,-1,0,AnimTypes.Count()-1);
        auto* type=unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : nullptr;
        if (type && (type->End>=0 || type->Get_Image_Data())) {
            const int flags=Ask(e,7,0,0,15);
            Coord pos=(flags&5) ? u.Center_Coord() : u.Fire_Coord(slot,Coord(0,0,0));
            e.position={pos.X,pos.Y,pos.Z};
            const int x=Ask(e,10,0,-32767,32767);
            const int y=Ask(e,11,0,-32767,32767);
            const int z=Ask(e,12,0,-32767,32767);
            if (flags&4) {
                Matrix3D axes;
                axes.Make_Identity();
                axes.Rotate_Z((flags&8 ? u.Turret_Facing() : u.PrimaryFacing.Current()).As_Radian32());
                axes.Translate(float(x),float(y),float(z));
                const auto offset=axes.Get_Translation();
                pos.X+=int(offset.X);
                pos.Y-=int(offset.Y);
                pos.Z+=int(offset.Z);
            } else {
                pos.X+=x;
                pos.Y+=y;
                pos.Z+=z;
            }
            if (Map.Is_Valid(pos.As_Cell())) {
                auto* anim=new AnimClass(type,pos);
                if (anim && anim->IsInLimbo) anim->Release();
                else if (anim) {
                    BindInvoker(*anim,&u,u.House);
                    if (flags&2) anim->Attach_To(&u);
                    e.instance=anim->Fetch_ID();
                    YR_ObjectRefV1 key{};
                    References::Find(YR_REF_ANIM,e.instance,&key);
                    Serial(e,key);
                    Ask(e,8,0,0,0);
                }
            }
        }
        return 2;
    }
    return decision;
}
}
