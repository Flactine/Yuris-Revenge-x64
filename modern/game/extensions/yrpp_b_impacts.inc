// SPDX-License-Identifier: GPL-3.0-or-later
// Included by bullet.cpp after the native types. No callback-owned memory
// survives another callback. Only copy the explicit list for this impact.
namespace {
struct ImpactArt {
    int mode=YR_B_ART_KEEP,depth=INT32_MIN,low=-1,high=-1,step=1;
    unsigned count=0;
    bool repeat=false;
    union {
        int32_t animations[YR_B_ART_CAP];
        YR_BFragmentRangeV1 ranges[YR_B_ART_CAP];
    };
    void Query(BulletClass& b,int kind,const Coord& pos,LandType land,bool ship) {
        using namespace GameExtensions::Battle;
        if (!Enabled(YR_B_IMPACT_STYLE) || !b.Warhead || !b.Class) return;
        QueryAt(&b,*b.Warhead,b.Firing_Owner(),b.Strength,kind,pos,land,ship);
    }
    void QueryAt(BulletClass* shot,const WarheadTypeClass& wh,HouseClass* owner,int damage,
                 int kind,const Coord& pos,LandType land,bool ship) {
        using namespace GameExtensions::Battle;
        auto e=Native(YR_B_IMPACT_STYLE,0,owner,shot ? shot->Firing_Unit() : nullptr,shot ? shot->TarCom : nullptr);
        e.kind=kind;
        if (!e.owner.generation) e.owner.generation=YR::Common::Scenario().generation;
        e.instance=shot ? shot->Fetch_ID() : 0;
        e.type_index=wh.Fetch_ID();
        e.position={pos.X,pos.Y,pos.Z};
        auto& s=e.data.scene;
        s.type_name=wh.Name();
        s.frame=int(land);
        s.resource=damage;
        s.palette=wh.MinDebris;
        s.brightness=wh.MaxDebris;
        s.facing=wh.DebrisTypes.Count();
        const auto& origin=shot ? shot->PositionCoord : pos;
        const auto& tile=Map[shot ? shot->Get_Coord() : pos];
        if (tile.Land_Type()==LAND_WATER) s.layer|=YR_B_WET_CELL;
        if (ship) s.layer|=YR_B_SURFACE_SHIP;
        if (wh.IsConventional) {
            s.layer|=YR_B_CONVENTIONAL;
            if (land==LAND_WATER && !tile.IsUnderBridge && origin.Z<Map.Get_Height_GL(origin)+LEVEL_LEPTON_H*2)
                s.layer|=YR_B_NATIVE_SPLASH;
        }
        if (shot && shot->Class->IsInvisible) s.layer|=YR_B_INVISIBLE_SHOT;
        const auto* r=Decide(e).impact_style;
        if (!r) return;
        const auto p=*r;
        // Validate before sampling or spawning. Lists are bounded by the ABI
        // and read once per detonation, never in a frame update or draw.
        if (p.mode==YR_B_ART_VOXELS) {
            if (p.count>unsigned(wh.DebrisTypes.Count())) return;
            for (unsigned i=0;i<p.count;++i) {
                const auto row=p.ranges[i];
                if (unsigned(row.slot)>=unsigned(wh.DebrisTypes.Count()) || !wh.DebrisTypes[row.slot] ||
                    row.minimum<0 || row.maximum<row.minimum || row.maximum>65535 ||
                    (i && row.slot<=ranges[i-1].slot)) return;
                ranges[i]=row;
            }
        } else if (p.count) {
            std::memcpy(animations,p.animations,p.count*sizeof(animations[0]));
            for (unsigned i=0;i<p.count;++i) {
                const int id=animations[i];
                auto* type=unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : nullptr;
                if (!type || (type->End<0 && !type->Get_Image_Data())) return;
            }
        }
        depth=p.z_adjust;
        low=p.scatter_min;
        high=p.scatter_max;
        step=p.damage_step;
        mode=p.mode;
        count=p.count;
        repeat=p.repeat!=0;
    }
    int Depth(const Coord& p) const { return depth==INT32_MIN ? Get_Explosion_Z(p) : depth; }
    void DrawImpact(BulletClass& b,const Coord& point,const Coord& blast,bool bright) const {
        DrawAt(&b,b.Warhead,nullptr,b.Strength,point,blast,bright);
    }
    void DrawAt(BulletClass* shot,const WarheadTypeClass* wh,HouseClass* owner,int strength,
                const Coord& point,const Coord& blast,bool bright) const {
        if (mode<YR_B_ART_PICK || !count) return;
        const unsigned n=mode==YR_B_ART_ALL ? count : 1;
        // Each requested effect creates one independent native animation.
        for (unsigned i=0;i<n && (!shot || shot->IsActive);++i) {
            unsigned at=i;
            if (mode==YR_B_ART_PICK && count>1) at=Random_Pick(0,int(count)-1);
            if (mode==YR_B_ART_DAMAGE) {
                const unsigned damage=strength<0 ? 0u-unsigned(strength) : unsigned(strength);
                at=std::min<unsigned>(count-1,damage/unsigned(step));
            }
            Coord pos=blast;
            if (low>=0) {
                const int distance=low==high ? low : Random_Pick(low,high);
                pos=distance ? Coord_Scatter(point,distance,false) : point;
                if (!Map.Is_Valid(pos.As_Cell())) pos=point;
            }
            auto* a=new AnimClass(AnimTypes[animations[at]],pos,0,1,ShapeFlags_Type(0x2600),Depth(pos));
            if (!a) continue;
            if (a->IsInLimbo) { a->Release(); continue; }
            GameExtensions::Battle::BindOwnedAnimation(*a,shot ? shot->Firing_Unit() : nullptr,shot ? shot->Firing_Owner() : owner);
            Mark_Bright_Anim(a,wh,bright);
        }
    }
};
void ImpactDebris(BulletClass& b,const Coord& point,LandType land) {
    const auto& wh=*b.Warhead;
    ImpactArt plan;
    plan.Query(b,YR_B_FRAGMENTS,point,land,false);
    if (plan.mode==YR_B_ART_OMIT) return;
    const bool custom=plan.mode!=YR_B_ART_KEEP;
    if (wh.MinDebris<0 || wh.MaxDebris<wh.MinDebris || wh.MaxDebris>65535) return;
    // Random_Pick includes both bounds, including a fixed MinDebris == MaxDebris.
    int left=Random_Pick(wh.MinDebris,wh.MaxDebris);
    const int slots=custom ? int(plan.count) : std::min<int>(wh.DebrisTypes.Count(),wh.DebrisMaximums.Count());
    if (custom ? plan.mode==YR_B_ART_VOXELS : wh.DebrisTypes.Count()>0) {
        if (slots<=0) return;
        // Walk only the configured type slots. Positive passes consume at
        // least one fragment. Bound empty rerolls, including all-zero lists.
        int empty=0;
        while (left>0 && b.IsActive) {
            const int before=left;
            bool possible=false;
            for (int i=0;i<slots && left>0 && b.IsActive;++i) {
                const int index=custom ? plan.ranges[i].slot : i;
                auto* type=wh.DebrisTypes[index];
                // The native constructor uses each of these as a divisor.
                if (!type || !(type->MaxXYVel>=0.5 && type->MaxXYVel<=INT_MAX/2) ||
                    !(type->MaxAngularVelocity>=type->MinAngularVelocity &&
                      type->MaxAngularVelocity-type->MinAngularVelocity<INT_MAX) ||
                    (!type->IsMeteor && !(type->MaxZVel>=type->MinZVel &&
                      type->MaxZVel-type->MinZVel<INT_MAX))) continue;
                const int maximum=custom ? plan.ranges[i].maximum : wh.DebrisMaximums[index];
                if (maximum<0) continue;
                possible|=maximum>0;
                int amount;
                if (custom) amount=Random_Pick(plan.ranges[i].minimum,maximum);
                else {
                    const int roll=int(Scen->RandomNumber);
                    amount=int((roll<0 ? 0u-unsigned(roll) : unsigned(roll))%(unsigned(maximum)+1));
                }
                amount=std::min<int>(amount,left);
                left-=amount;
                for (int j=0;j<amount && b.IsActive;++j)
                    new VoxelAnimClass(type,custom ? b.Get_Coord() : b.Center_Coord(),custom ? b.Firing_Owner() : nullptr);
            }
            if ((custom && !plan.repeat) || !possible) break;
            empty=left==before ? empty+1 : 0;
            if (empty>=32) break;
        }
    } else {
        const int n=custom ? int(plan.count) : Rule->MetallicDebris.Count();
        if (n<=0) return;
        for (;left>0 && b.IsActive;--left) {
            const int index=Random_Pick(0,n-1);
            auto* type=custom ? AnimTypes[plan.animations[index]] : Rule->MetallicDebris[index];
            if (!type) continue;
            auto* a=custom ? new AnimClass(type,b.Get_Coord()) :
                new AnimClass(type,b.Center_Coord()+Coord(0,0,20),0,1,ShapeFlags_Type(0x600),0,false);
            if (a && custom) {
                if (a->IsInLimbo) { a->Release(); continue; }
                if (auto* h=b.Firing_Owner()) a->FUN_00424CA0(h);
                GameExtensions::Battle::BindInvoker(*a,b.Firing_Unit(),b.Firing_Owner());
            }
        }
    }
}
}

// GenericWarhead resolves area damage directly. Reuse the impact selection
// without making a projectile, modifying the damage or dispatching hit logic twice.
void GameExtensions::Battle::WarheadImpact(const WarheadTypeClass& wh,HouseClass* owner,YR_BPointV1 at,int damage)
{
    const Coord pos(at.x,at.y,at.z);
    const LandType land=Map[pos].Land_Type();
    ImpactArt art;
    if (Enabled(YR_B_IMPACT_STYLE))
        art.QueryAt(nullptr,wh,owner,damage,YR_B_HIT_ART,pos,land,false);
    if (art.mode!=YR_B_ART_KEEP) {
        art.DrawAt(nullptr,&wh,owner,damage,pos,pos,wh.IsBright);
        return;
    }
    const auto* type=Combat_Anim(damage,&wh,land,pos);
    if (!type || (type->End<0 && !type->Get_Image_Data())) return;
    if (auto* anim=new AnimClass(type,pos,0,1,ShapeFlags_Type(0x2600),art.Depth(pos))) {
        if (anim->IsInLimbo) { anim->Release(); return; }
        BindOwnedAnimation(*anim,nullptr,owner);
        Mark_Bright_Anim(anim,&wh);
    }
}
