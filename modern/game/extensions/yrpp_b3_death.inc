// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "yrpp_b3_policy.inc"
#include "rule_views.h"
#include "anim.h"
#include "animtype.h"
#include "vanim.h"
#include "vanimtype.h"
#include "scenario.h"
#include "ccrand.h"

namespace GameExtensions::Battle::DeathArt {
template<class Actor>
YR_BEventV1 Context(const Actor& u,int stage,int kind,int value) {
    auto e=Native(stage,value,u.House,&u);
    e.kind=kind;
    const auto* t=u.Techno_Type_Class();
    e.type_index=t->Fetch_Heap_ID();
    e.instance=u.Fetch_ID();
    const auto at=u.Center_Coord();
    e.position={at.X,at.Y,at.Z};
    auto& s=e.data.scene;
    s.type_name=t->Name();
    s.layer=u.Fetch_RTTI();
    s.facing=u.PrimaryFacing.Current().As_Int()&65535;
    s.brightness=u.SecondaryFacing.Current().As_Int()&65535;
    return e;
}
template<class Actor>
int Fragments(Actor& u) {
    const auto& t=*u.Techno_Type_Class();
    if (t.MinDebris<0 || t.MaxDebris<t.MinDebris || t.MaxDebris<=0 || t.MaxDebris>65535) return 0;
    const int slots=t.DebrisTypes.Count();
    const int caps=t.DebrisMaximums.Count();
    int policy=-1;
    YR_BEventV1 e{};
    if (slots && Enabled(YR_B_DEATH_ART)) {
        e=Context(u,YR_B_DEATH_ART,1,-1);
        e.data.scene.frame=slots;
        e.data.scene.resource=caps;
        e.data.scene.palette=t.MinDebris;
        e.data.scene.observer=t.MaxDebris;
        policy=Reduce(e,0,1);
    }
    const int order=policy<0 ? 0 : B3::Aim(YR_AIM_DEBRIS_ORDER,t.Name(),u.Fetch_ID(),Frame,0,
        1,0,3,slots,caps);
    int left=Random_Pick(t.MinDebris,t.MaxDebris-(!(order&1) && t.MaxDebris>t.MinDebris ? 1 : 0));
    if (!slots) return left;
    // Read only the ordered slots in this death. A productive pass spends
    // at least one unit of the budget. Stop empty or malformed rerolls.
    int empty=0;
    do {
        const int before=left;
        bool possible=false;
        for (int step=0;step<slots && left>0 && u.IsActive;++step) {
            const int i=(order&2) ? slots-1-step : step;
            auto* fx=t.DebrisTypes[i];
            if (!fx || !(fx->MaxXYVel>=0.5 && fx->MaxXYVel<=INT_MAX/2) ||
                !(fx->MaxAngularVelocity>=fx->MinAngularVelocity &&
                  fx->MaxAngularVelocity-fx->MinAngularVelocity<INT_MAX) ||
                (!fx->IsMeteor && !(fx->MaxZVel>=fx->MinZVel && fx->MaxZVel-fx->MinZVel<INT_MAX))) continue;
            int maximum=i<caps ? t.DebrisMaximums[i] : -1;
            int minimum=0;
            if (policy>=0) {
                e.data.scene.frame=i;
                e.data.scene.resource=left;
                e.kind=2;
                e.original=e.current=maximum;
                maximum=Reduce(e,0,65535);
                if (maximum<0 || maximum>65535) continue;
                e.kind=3;
                e.data.scene.palette=maximum;
                e.original=e.current=0;
                minimum=Reduce(e,0,maximum);
                e.data.scene.palette=t.MinDebris;
            }
            if (maximum<0) continue;
            possible|=maximum>0;
            int amount;
            if (policy<0) {
                const int roll=int(Scen->RandomNumber);
                amount=int((roll<0 ? 0u-unsigned(roll) : unsigned(roll))%(unsigned(maximum)+1));
            } else amount=Random_Pick(minimum,maximum);
            if (amount>left) amount=left;
            left-=amount;
            for (int j=0;j<amount && u.IsActive;++j)
                new VoxelAnimClass(fx,u.Center_Coord(),u.House);
        }
        if (!possible || policy==1 || !u.IsActive) break;
        empty=before==left ? empty+1 : 0;
    } while (left && empty<32);
    return u.IsActive ? left : 0;
}
template<class Unit>
void Destroy(Unit& u) {
    const auto& list=u.Class->DestroyAnim;
    if (!list.Count()) return;
    int slot=-1;
    if (Enabled(YR_B_DEATH_ART)) {
        auto e=Context(u,YR_B_DEATH_ART,4,-1);
        e.data.scene.resource=list.Count();
        slot=Reduce(e,0,list.Count()); // count requests native random with metadata
    }
    const auto* fx=slot<0 || slot==list.Count() ? list.Random_Pick(Scen->RandomNumber) : list[slot];
    if (!fx || (fx->End<0 && !fx->Get_Image_Data())) return;
    auto* anim=new AnimClass(fx,u.PositionCoord);
    if (!anim) return;
    if (anim->IsInLimbo) { anim->Release(); return; }
    if (slot<0) return;
    if (u.House) anim->FUN_00424CA0(u.House);
    auto e=Context(u,YR_B_DEATH_ART,5,0);
    e.instance=anim->Fetch_ID();
    e.data.scene.resource=fx->Fetch_Heap_ID();
    Reduce(e,0,0);
}
template<class Unit>
AnimTypeClass* DeploymentAnimation(const Unit& u) {
    const auto* view=RuleViews::Type(u.Class);
    if (!view || view->deploying_anims.empty()) return u.Class->DeployingAnim;
    const auto& list=view->deploying_anims;
    const unsigned n=unsigned(list.size());
    // Mix accepts power-of-two directional lists (8..65536); other lengths
    // deliberately use the first item. Match fixed-point facing rounding.
    if (n<8 || n>65536 || (n&(n-1))) return list[0];
    const unsigned facing=unsigned(u.PrimaryFacing.Current().As_Int())&65535;
    const unsigned index=((facing*n+32768)/65536+n/8)&(n-1);
    return list[index];
}
template<class Unit>
int Playback(Unit& u,bool undo) {
    const auto* animation=DeploymentAnimation(u);
    if (!animation) return 0;
    const auto* view=RuleViews::Type(u.Class);
    if (view && view->deploy_art) return undo && view->deploy_reverse ? 2 : 1;
    if (!Enabled(YR_B_DEPLOY_ART)) return 0;
    const auto& fx=*animation;
    auto e=Context(u,YR_B_DEPLOY_ART,undo ? 2 : 1,0);
    e.data.scene.resource=fx.Fetch_Heap_ID();
    e.data.scene.frame=fx.Rate;
    e.data.scene.flags=(fx.Normalized ? 1 : 0)|(fx.Reverse ? 2 : 0);
    return Reduce(e,0,2);
}
inline int DurationFrames(const AnimClass& a) {
    const int frames=(a.Reverse || a.Type->Reverse) ? a.Type->LoopEnd-1 : a.Type->End;
    return frames>0 ? frames : 1;
}
}
