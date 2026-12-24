// SPDX-License-Identifier: GPL-3.0-or-later
bool ExtraShadow(int kind,int type,const char* name) noexcept {
    if (!Enabled(YR_B_EXTRA_SHADOW)) return true;
    auto e=Native(YR_B_EXTRA_SHADOW,1);
    e.kind=kind;
    e.type_index=type;
    e.data.scene.type_name=name;
    return Reduce(e,0,1)!=0;
}
int DebrisImpact(int kind,int type,const char* name,HouseClass* owner,TechnoClass* invoker,YR_BPointV1 at,
    bool water,bool meteor,int damage,const WarheadTypeClass* wh,const AnimTypeClass* expire) {
    if (!Enabled(YR_B_DEBRIS_IMPACT) || damage==INT32_MIN) return -1;
    const Coord point(at.x,at.y,at.z);
    if (!Map.Is_Valid(point.As_Cell())) return -1;
    auto e=Native(YR_B_DEBRIS_IMPACT,0,owner,invoker);
    if (!e.owner.generation) e.owner.generation=YR::Common::Scenario().generation;
    e.kind=kind;
    e.type_index=type;
    e.position=at;
    e.data.scene.type_name=name;
    e.data.scene.frame=wh ? wh->Fetch_ID() : -1;
    e.data.scene.layer=(water ? 1 : 0)|(meteor ? 2 : 0);
    e.data.scene.resource=damage;
    const auto* choice=Decide(e).landing;
    if (!choice) return -1;
    const auto plan=*choice;
    const auto spawn=[&](const AnimTypeClass* fx,int height,int z) {
        if (!fx) return;
        auto* a=new AnimClass(fx,point+Coord(0,0,height),0,1,
            ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|(z ? SHAPE_ZGRAD : 0)),z);
        if (!a) return;
        if (a->IsInLimbo) { a->Release(); return; }
        if (owner) a->FUN_00424CA0(owner);
        BindInvoker(*a,invoker,owner);
    };
    if (water && !(plan.flags&YR_B_EXPLODE_WATER)) {
        // Only two bounded per-impact lists. Validate every entry before
        // either sample, and finish both samples before nested callbacks.
        const auto valid=[](const int32_t* ids,unsigned n) {
            for (unsigned i=0;i<n;++i) {
                auto* fx=unsigned(ids[i])<unsigned(AnimTypes.Count()) ? AnimTypes[ids[i]] : nullptr;
                if (!fx || (fx->End<0 && !fx->Get_Image_Data())) return false;
            }
            return true;
        };
        if (!valid(plan.wakes,plan.wake_count) || !valid(plan.splashes,plan.splash_count)) return -1;
        const auto select=[](const int32_t* ids,unsigned n,bool random)->const AnimTypeClass* {
            if (!n) return nullptr;
            const int last=int(n)-1;
            return AnimTypes[ids[random && last ? Random_Pick(0,last) : last]];
        };
        const auto* wake=select(plan.wakes,plan.wake_count,true);
        const auto* splash=select(plan.splashes,plan.splash_count,plan.flags&YR_B_RANDOM_SPLASH);
        spawn(wake,0,0);
        spawn(splash,kind==YR_B_ANIMATION ? 3 : meteor ? 5 : 10,0);
        return 0;
    }
    const BulletTypeClass* projectile=nullptr;
    if (wh && (plan.flags&YR_B_FULL_BLAST)) {
        if (unsigned(plan.projectile)>=unsigned(BulletTypes.Count())) return -1;
        projectile=BulletTypes[plan.projectile];
        if (!projectile || projectile->Cluster!=1 || projectile->IsAirburst ||
            projectile->Splits || projectile->ShrapnelWeapon) return -1;
    }
    spawn(expire,0,-30);
    if (!wh) return 1;
    if (projectile) {
        auto* shot=Create_Bullet(projectile,&Map[point],invoker,damage,wh,100,wh->IsBright);
        if (shot) {
            if (owner) {
                shot->FiringOwnerSlot=owner->HeapID;
                shot->FiringOwnerID=owner->Fetch_ID();
            }
            shot->SourceCoords=point;
            shot->TargetCoords=point;
            shot->PositionCoord=point;
            shot->Detonate(point);
            shot->Release();
            return 1;
        }
    }
    if (damage) {
        Explosion_Damage(point,damage,invoker,wh,true,owner);
        if (wh->IsBright) Combat_Lighting(point,damage,wh);
    }
    return 1;
}
