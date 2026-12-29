// SPDX-License-Identifier: GPL-3.0-or-later
// Visit the swept segment instead of the end cell. Keep a sorted sliding
// contact window so overlap across cells and bridge decks cannot double-hit.
namespace {
bool TravelHit(BulletClass& b,TechnoClass& target,const YR_ProjectileTravelV1& cfg,WarheadTypeClass* wh) {
    const YR::Common::Combat::Engine::Identity parent(&b);
    auto* owner=b.Firing_Owner();
    auto* firer=b.Firing_Unit();
    const double range=b.Flow.attenuationRange;
    const double d=b.PositionCoord.Distance_To(b.SourceCoords);
    const double edge=d>=range ? cfg.edge : d<=CELL_LEPTON ? 1. :
        1.+(cfg.edge-1.)*(d-CELL_LEPTON)/(range-CELL_LEPTON);
    int damage=FlowDamage(b.Flow.proximityDamage,b.Flow.firepower*edge);
    if (cfg.direct) {
        target.Take_Damage(damage,0,wh,firer,false,false,owner);
    } else {
        const int slot=GameExtensions::Battle::PrepareDefaultProjectile();
        if (slot<0) return true;
        const Coord at=cfg.medial ? b.PositionCoord : target.Get_Coord();
        if (auto* shot=Create_Bullet(BulletTypes[slot],cfg.medial ? nullptr : &target,firer,damage,wh,100,wh->IsBright)) {
            shot->FiringOwnerSlot=b.FiringOwnerSlot;shot->FiringOwnerID=b.FiringOwnerID;
            shot->SourceCoords=shot->TargetCoords=at;shot->PositionCoord=at;
            const YR::Common::Combat::Engine::Identity issued(shot);
            shot->Bullet_Explodes(true);
            if (issued.Matches(shot)) shot->Release();
        }
    }
    if (!parent.Matches(&b) || !b.IsActive || b.IsInLimbo) return false;
    b.Strength=FlowDamage(b.Strength,cfg.attenuation);
    b.Flow.damage=FlowDamage(b.Flow.damage,cfg.attenuation);
    b.Flow.proximityDamage=FlowDamage(b.Flow.proximityDamage,cfg.attenuation);
    return true;
}
bool TravelContacts(BulletClass& b,const Coord& end,FlowRef& blocker,bool& last) {
    const auto* rule=GameExtensions::Phase3Rules::Travel(b.Class);
    if (!rule || !Map.Is_Valid(b.PositionCoord.As_Cell()) || !Map.Is_Valid(end.As_Cell())) return true;
    const auto cfg=*rule;
    auto* wh=cfg.impactWarhead;
    if (!wh) wh=b.Warhead;
    if (!wh) return true;
    const auto* bounds=GameExtensions::RuleViews::Impact(wh->Name());
    const double above=bounds ? bounds->above : 0.,below=bounds ? bounds->below : 1.;
    const Coord start=b.PositionCoord;
    const auto delta=end-start;
    const double x=delta.X,y=delta.Y,z=cfg.sphere ? delta.Z : 0;
    const double length=x*x+y*y+z*z;
    const int reach=cfg.radius+int(std::hypot(x,y)*.5)+2;
    const Cell center=Coord(start.X+delta.X/2,start.Y+delta.Y/2,start.Z).As_Cell();
    auto* owner=b.Firing_Owner();
    auto& seen=shotContacts[&b];
    size_t kept=0;
    for (auto entry:seen) {
        if (entry.ticks<=0) continue;
        --entry.ticks;
        seen[kept++]=entry;
    }
    seen.resize(kept);
    struct Candidate { FlowRef ref; double distance; };
    std::vector<Candidate> batch;
    const auto* obstacle=blocker.live();
    auto visit=[&](TechnoClass* t) {
        if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0 || t->IsSinking ||
            t->DestructionSettled || t==b.Firing_Unit() || t->IsBeingWarpedOut() ||
            (!cfg.allies && owner && t!=b.TarCom && owner->Is_Ally(t->House))) return;
        // Reject before reserving a contact or consuming the last hit.
        if (t->TClass && t->TClass->MaxStrength>0 && (above>0. || below<1.)) {
            const double fraction=double(t->Strength)/t->TClass->MaxStrength;
            if (fraction<=above || fraction>below) return;
        }
        const auto pos=t->Get_Coord();
        const double a=pos.X-start.X,c=pos.Y-start.Y,h=cfg.sphere ? pos.Z-start.Z : 0;
        const double dot=a*x+c*y+h*z;
        if (dot<0.) return;
        double radius=cfg.radius;
        if (t->Fetch_RTTI()==RTTI_BUILDING) {
            auto* type=static_cast<BuildingClass*>(t)->Class;
            if (!type || type->IsInvisibleInGame) return;
            radius+=64.*(type->Width()+type->Height(false));
        }
        const double f=length ? (std::min)(1.,dot/length) : 0.;
        auto sq=[](double n){return n*n;};
        // Mix compares the truncated distance to the inclusive radius.
        if (sq(a-x*f)+sq(c-y*f)+sq(h-z*f)>=sq(radius+1.)) return;
        const int id=t->Fetch_ID();
        const auto it=std::lower_bound(seen.begin(),seen.end(),id,[](Contact v,int key){return v.id<key;});
        if (it!=seen.end() && it->id==id) {it->ticks=5;return;}
        seen.insert(it,{id,5});
        const auto ds=pos-b.SourceCoords;
        batch.push_back({FlowRef(t),sq(ds.X)+sq(ds.Y)+sq(ds.Z)});
    };
    AresFlight::AirburstCells(center,double(reach)/CELL_LEPTON+1.415,[&](Cell cell){
        if (!Map.Is_Valid(cell)) return;
        for (int deck=0;deck<2;++deck)
            for (auto* o=Map[cell].Cell_Occupier(deck!=0);o;o=o->Next) visit(As_Techno(o));
    });
    if (cfg.flight) FlowAir(center,reach,visit);
    if (b.Flow.impacts>0 && batch.size()>unsigned(b.Flow.impacts))
        std::sort(batch.begin(),batch.end(),[](const Candidate& a,const Candidate& c){
            return a.distance!=c.distance ? a.distance<c.distance : a.ref.id<c.ref.id;
        });
    // Damage callbacks may remove the carrier, this projectile or later targets.
    // No cell-list pointers or iterators survive across a damage callback.
    for (const auto& hit:batch) {
        auto* t=static_cast<TechnoClass*>(hit.ref.live());
        if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0) continue;
        if (t==obstacle) break;
        // Mix reserves the last contact for DetonateOnObstacle. The
        // current volley still uses the original target and may end the shot.
        if (b.Flow.impacts==1) {
            blocker=hit.ref;
            last=true;
            break;
        }
        const auto kind=t->Fetch_RTTI();
        if (!cfg.vehicles && (kind==RTTI_UNIT || kind==RTTI_AIRCRAFT)) continue;
        if (kind==RTTI_BUILDING && !(t->IsStrange() ? cfg.vehicles : cfg.buildings)) continue;
        if (!TravelHit(b,*t,cfg,wh)) return false;
        if (b.Flow.impacts>0) --b.Flow.impacts;
    }
    return true;
}
bool TravelObstacle(BulletClass& b,const FlowRef& blocker,bool last,Coord& end,bool& forced,bool& collided,bool& clipped) {
    // The volley may have removed or recycled the candidate.
    auto* t=static_cast<TechnoClass*>(blocker.live());
    if (!t || !t->IsActive || t->IsInLimbo || t->Strength<=0) return true;
    b.Assign_Target(t);
    if (last) {
        const Coord start=b.PositionCoord;
        const auto delta=end-start;
        const double step=start.Distance_To(end);
        const double distance=start.Distance_To(t->Get_Coord());
        if (step>0. && distance<step) {
            const double scale=distance/step;
            end=start+Coord(int(delta.X*scale),int(delta.Y*scale),int(delta.Z*scale));
        }
        forced=clipped=true;collided=false;
    }
    if (!b.Flow.impacts) return true;
    const auto* rule=GameExtensions::Phase3Rules::Travel(b.Class);
    if (!rule) return true;
    const auto cfg=*rule;
    auto* wh=cfg.impactWarhead ? cfg.impactWarhead:b.Warhead;
    if (wh && !TravelHit(b,*t,cfg,wh)) return false;
    if (last) {
        b.Flow.impacts=0;
        shotContacts.erase(&b);
    }
    return true;
}
}
