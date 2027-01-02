// SPDX-License-Identifier: GPL-3.0-or-later
// Included once in GameExtensions::Battle after the reference adapters.
void Audience(YR_BEventV1& e,const TechnoClass& actor) noexcept {
    auto* h=actor.House;
    auto& a=e.data.audience;
    a.subject=HouseKey(h);
    a.viewer=HouseKey(PlayerPtr);
    a.type_name=actor.TClass ? actor.TClass->Name() : nullptr;
    a.country=h && h->Class ? h->Class->Name() : nullptr;
    a.relation=!h || !PlayerPtr ? 0 : h==PlayerPtr ? 1 : h->Is_Ally(PlayerPtr) ? 2 : 3;
}
SightAudience::SightAudience(const TechnoClass& actor,int phase,bool explicitHouse) noexcept :
    previous(choice) {
    choice=-1;
    if (explicitHouse || !PlayerPtr || !actor.House || !actor.TClass ||
        !Enabled(YR_B_SIGHT_SHARE) || unsigned(phase-1)>2) return;
    auto e=Native(YR_B_SIGHT_SHARE,-1,actor.House,&actor);
    e.kind=phase;
    e.instance=actor.Fetch_ID();
    e.type_index=actor.TClass->Fetch_Heap_ID();
    const auto& p=actor.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    Audience(e,actor);
    choice=Reduce(e,0,1);
}
int RevealRadius(const TechnoClass& actor,int original) noexcept {
    if (!Enabled(YR_B_REVEAL_RADIUS) || !actor.TClass || actor.Fetch_RTTI()!=RTTI_BUILDING) return -1;
    auto e=Native(YR_B_REVEAL_RADIUS,-1,actor.House,&actor);
    e.instance=actor.Fetch_ID();
    e.type_index=actor.TClass->Fetch_Heap_ID();
    const auto& p=actor.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    e.data.scene.resource=original;
    e.data.scene.type_name=actor.TClass->Name();
    return Reduce(e,0,MAP_CELL_W);
}

bool RecruitMatch(const TechnoTypeClass* actual,const TechnoTypeClass* requested,bool original) noexcept {
    if (original || !actual || !requested || actual==requested || !Enabled(YR_B_RECRUIT_MATCH) ||
        actual->Fetch_RTTI()!=requested->Fetch_RTTI()) return original;
    int kind;
    switch (actual->Fetch_RTTI()) {
    case RTTI_INFANTRYTYPE: kind=YR_TECHNO_INFANTRY; break;
    case RTTI_UNITTYPE: kind=YR_TECHNO_UNIT; break;
    case RTTI_AIRCRAFTTYPE: kind=YR_TECHNO_AIRCRAFT; break;
    default: return original;
    }
    const int a=actual->Fetch_Heap_ID(),b=requested->Fetch_Heap_ID();
    if (a<0 || b<0 || a==b) return original;
    auto e=Native(YR_B_RECRUIT_MATCH,0);
    e.kind=kind;
    e.type_index=a;
    e.data.match={actual->Name(),requested->Name(),b};
    // An alias is additive. A later provider cannot revoke an accepted pair.
    return Reduce(e,1,1)==1;
}

const AnimTypeClass* Wake(const TechnoClass& actor,int kind,const AnimTypeClass* fallback) noexcept {
    if (!Enabled(YR_B_WAKE) || !actor.TClass) return fallback;
    auto e=Native(YR_B_WAKE,-2,actor.House,&actor);
    e.kind=kind;
    e.instance=actor.Fetch_ID();
    e.type_index=actor.TClass->Fetch_Heap_ID();
    const auto& p=actor.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    e.data.scene.type_name=actor.TClass->Name();
    e.data.scene.resource=fallback ? int(fallback->Fetch_Heap_ID()) : -1;
    const int i=Reduce(e,-1,AnimTypes.Count()-1);
    if (i==-1) return nullptr;
    auto* type=i>=0 ? AnimTypes[i] : nullptr;
    return type && (type->End>=0 || type->Get_Image_Data()) ? type : fallback;
}
int RocketPhase(const TechnoClass& actor,int phase,int original) noexcept {
    if (!Enabled(YR_B_ROCKET) || !actor.TClass) return original;
    auto e=Native(YR_B_ROCKET,original,actor.House,&actor);
    e.kind=phase;
    e.instance=actor.Fetch_ID();
    e.type_index=actor.TClass->Fetch_Heap_ID();
    const auto& p=actor.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    e.data.scene.type_name=actor.TClass->Name();
    return Reduce(e,0,phase ? INT_MAX : 1);
}

namespace {
YR_BQueueV1 Economy(HouseClass& h,int op,int category,int index,int naval,int option) noexcept {
    return {op,category,index,naval,option,h.Power,h.Drain,h.Available_Money(),h.KeepAliveCount,h.KeepAliveBuildings};
}
FootClass *cursor,*firstMember;
int32_t __cdecl NextMember(void* context,YR_TechnoRefV1* out) noexcept {
    if (!out && context==&cursor && InCallback()) { cursor=firstMember; return 1; }
    if (context!=&cursor || !out || !cursor || !InCallback()) return 0;
    auto* current=cursor;
    cursor=current->Member;
    *out=Ref(current);
    return out->registration ? 1 : -1;
}
int32_t __cdecl Actor(const YR_TechnoRefV1* ref,int32_t slot,YR_BActorV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread()) return 0;
    auto* t=Live(ref);
    if (!t || !t->TClass || slot< -1 || slot>=TechnoTypeClass::MAX_WEAPONS) return 0;
    auto pos=t->Center_Coord();
    YR_BActorV1 a{sizeof(a),HouseKey(t->House),{pos.X,pos.Y,pos.Z},t->Ammo,t->DriverKilled,t->Strength,-1,0,0,-1};
    a.falling=t->IsFalling; a.shield=t->ShieldData.HP;
    a.mission=int(t->CurrentMission); a.armor=int(t->TClass->Armor);
    if (t->Is_Foot()) a.parasite=Ref(static_cast<FootClass*>(t)->ParasiteEatingMe);
    if (slot>=0) {
        if (!t->Is_Valid_Weapon_Index(slot)) return 0;
        const auto* w=t->Get_Class_Weapon_Data(slot);
        if (!w || !w->Weapon) return 0;
        a.weapon=w->Weapon->Fetch_ID();
        a.range=w->Weapon->Range;
        a.damage=w->Weapon->Attack;
        if (w->Weapon->WarheadPtr) a.warhead=w->Weapon->WarheadPtr->Fetch_ID();
    }
    if (out->struct_size>=sizeof(YR_BLauncherV1)) {
        if (!t->House || !Rule) return 0;
        a.struct_size=sizeof(YR_BLauncherV1);
        const int burst=slot<0 ? 0 : t->Get_Class_Weapon_Data(slot)->Weapon->Burst;
        const YR_BLauncherV1 row{a,t->BurstIndex,burst,PayloadFactor(*t),
            t->Has_Ability(ABILITY_FIREPOWER) ? Rule->VeteranCombat : 1.0};
        if (out->struct_size>=sizeof(YR_BActorStateV1)) {
            YR_BActorStateV1 state{row,Ref(t->TarCom),t->TClass->MaxStrength,
                2-t->Veterancy.Remaining_Levels(),int(t->IsIronCurtained()),int(t->ForceShielded),
                int(t->EMPLockRemaining),int(t->Deactivated),int(t->IsInTransport),int(t->IsSinking),
                int(t->Layer==LAYER_UNDERGROUND),int(t->IsBeingWarpedOut()),int(t->IsInLimbo),
                int(t->IsActive && t->Strength>0 && !t->DestructionSettled),t->GattlingValue,t->CurrentGattlingStage};
            state.launcher.base.struct_size=sizeof(state);
            std::memcpy(out,&state,sizeof(state));
        } else std::memcpy(out,&row,sizeof(row));
    } else *out=a;
    return 1;
}
HouseClass* House(YR_BHouseV1 key) noexcept {
    if (!YR::Common::OnSimulationThread() || !YR::Common::Scenario().Accepts(key.generation) ||
        unsigned(key.slot)>=unsigned(Houses.Count())) return nullptr;
    auto* h=Houses[key.slot];
    return h && h->Fetch_ID()==key.id ? h : nullptr;
}
YR_BSuperV1 State(const SuperClass& s) noexcept {
    return {sizeof(YR_BSuperV1),s.IsPresent,s.IsReady,int(s.Is_Suspended()),s.IsOneTime,s.Control.Value(),s.ShotsFired,
        0,0,0,0,s.Class->SW.Shots,s.Class->SW.Amount,s.Class->SW.MinRange,s.Class->SW.MaxRange};
}
// Grant returns the old timer transition, not whether the slot became
// present. Test the postcondition before updating the local sidebar.
int GrantSlot(SuperClass& sw,int index,int option) noexcept {
    if (sw.IsPresent) return YR_B_SW_REJECT;
    sw.Grant(option&1,false,option&2);
    if (!sw.IsPresent) return YR_B_SW_REJECT;
    // Local widgets can be absent during headless simulation or UI teardown.
    // Grant itself has already marked the super list dirty for the next bind.
    if (sw.House==PlayerPtr && SidebarSurface && SidebarDrawer && TacticalMap && AresSW::Visible(sw)) {
        Map.Add(RTTI_SPECIAL,index);
        Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(RTTI_SUPERWEAPON,sw.Class->Fetch_Heap_ID(),false));
    }
    return 1;
}
int RunSuper(YR_BHouseV1 key,int32_t index,int32_t action,
    int32_t option,int32_t x,int32_t y,YR_BSuperV1* out) noexcept {
    auto* h=House(key);
    if (!h || h->IsDefeated || unsigned(index)>=unsigned(h->SuperWeapon.Count())) return YR_SIM_EXPIRED;
    auto* s=h->SuperWeapon[index];
    if (!s || !s->Class || s->House!=h) return YR_B_SW_ABSENT;
    ReadOnlyScope guard;
    auto state=State(*s);
    const bool inBounds=unsigned(x)<MAP_CELL_W && unsigned(y)<MAP_CELL_H;
    *out=state;
    if (action==YR_B_SW_INSPECT) {
        out->available=AresSW::Available(*s);
        out->affordable=AresSW::Affordable(*s);
        out->allowed=AresSW::ConstraintsMet(*s);
        out->valid=inBounds && AresSW::Valid(*s,Cell(x,y),!h->Is_Human_Player());
        return 1;
    }
    if (s->Firing) return YR_B_SW_BUSY;
    if (action==YR_B_SW_GRANT) {
        if (unsigned(option)>3) return YR_SIM_BAD_ARGUMENT;
        return GrantSlot(*s,index,option);
    }
    if (action==YR_B_SW_FIRE || action==YR_B_SW_STRIKE) {
        if (unsigned(option)>3) return YR_SIM_BAD_ARGUMENT;
        if (!inBounds) return YR_B_SW_TARGET;
        if (action==YR_B_SW_STRIKE) return SubmitSuper(*s,x,y,option,true);
    }
    if (!s->IsPresent) return YR_B_SW_ABSENT;
    switch (action) {
    case YR_B_SW_LOSE: return s->Lose() ? 1 : YR_B_SW_REJECT;
    case YR_B_SW_HOLD:
        if (unsigned(option)>1) return YR_SIM_BAD_ARGUMENT;
        return s->SetOnHold(option!=0) ? 1 : YR_B_SW_REJECT;
    case YR_B_SW_CHARGE:
        if (unsigned(option)>100) return YR_SIM_BAD_ARGUMENT;
        if (!AllowCharge(*s)) return YR_B_SW_CONSTRAINT;
        s->SetCharge(option);
        return 1;
    case YR_B_SW_FIRE:
        if (!inBounds) return YR_B_SW_TARGET;
        if (s->Is_Suspended()) return YR_B_SW_SUSPENDED;
        if (!YR::Common::SuperWeapons::Ready(*s)) return YR_B_SW_WAIT;
        if (!AresSW::Affordable(*s)) return YR_B_SW_COST;
        if (!YR::Common::SuperWeapons::Available(*s)) return YR_B_SW_CONSTRAINT;
        return SubmitSuper(*s,x,y,option,false);
    default: return YR_SIM_BAD_ARGUMENT;
    }
}
int32_t __cdecl SuperAction(uint64_t token,YR_BHouseV1 key,int32_t index,int32_t action,
    int32_t option,int32_t x,int32_t y,YR_BSuperV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || (action && !SimulationBridge::Authorized(token))) return 0;
    return RunSuper(key,index,action,option,x,y,out);
}
struct Chain {
    int depth,remaining,parents[16];
};
thread_local Chain chain{};
}
namespace {
void Notice(const HouseClass&,unsigned,const SuperClass*,int,int,bool) noexcept;
int ApplyPlanRow(const YR_BEventV1& e,const YR_BSuccessorV1& row,bool after) noexcept {
    auto* h=House(e.owner);
    if (!h || h->IsDefeated) return YR_SIM_EXPIRED;
    const auto i=row.index;
    if (!after) {
        if (row.action!=YR_B_PLAN_STORE || row.flags< -1 ||
            unsigned(i)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[i]) return YR_SIM_BAD_ARGUMENT;
        return StoreBuilding(h,i,row.flags);
    }
    const int charge=row.flags&~YR_B_GRANT_ONCE;
    if (row.action!=YR_B_PLAN_ADJUST || !row.flags ||
        (charge && charge!=YR_B_RESET_CHARGE && charge!=YR_B_READY_CHARGE &&
         !((charge==YR_B_RESET_NEW || charge==YR_B_READY_NEW) && (row.flags&YR_B_GRANT_ONCE)))) return YR_SIM_BAD_ARGUMENT;
    if (unsigned(i)>=unsigned(h->SuperWeapon.Count())) return YR_SIM_EXPIRED;
    auto* s=h->SuperWeapon[i];
    if (!s || !s->Class || s->House!=h || s->Class->Fetch_Heap_ID()!=i) return YR_B_SW_ABSENT;
    if (s->Firing) return YR_B_SW_BUSY;
    const bool absent=!s->IsPresent;
    if (absent && !(row.flags&YR_B_GRANT_ONCE)) return YR_B_SW_ABSENT;
    if (!absent && (!charge || charge==YR_B_RESET_NEW || charge==YR_B_READY_NEW)) return YR_B_SW_REJECT;
    // Check the whole row before a one-time grant. Never drain a running
    // toggle or set the timer on a resource-backed super.
    if (charge && (!AllowCharge(*s) || (s->Class->UseChargeDrain &&
        s->ChargeDrainState==SuperClass::FIRESTORM_ON))) return YR_B_SW_CONSTRAINT;
    ReadOnlyScope guard;
    if (absent && GrantSlot(*s,i,1)!=1) return YR_B_SW_REJECT;
    if (charge) {
        // SW.Link changes charge, not power or manual timer ownership.
        if (charge==YR_B_RESET_CHARGE || charge==YR_B_RESET_NEW) {
            // Only the matching local second click belongs to this reset.
            // Resolve the same fallback as Select for an implicit warp.
            if (!absent && h==PlayerPtr && h->ChronoSourceIndex==i &&
                s->Class->Type==SUPER_CHRONO_SPHERE && s!=TeamChrono::Detail::source &&
                unsigned(Map.IsTargettingMode)<unsigned(h->SuperWeapon.Count()) &&
                int(Map.IsTargettingMode)==AresPowers::WarpIndex(*s->Class))
                Map.IsTargettingMode=SUPER_NONE;
            s->Reset();
        } else {
            const bool active=s->Control.Is_Active();
            s->SetCharge(100);
            if (!active) s->Control.Stop();
            s->OldStage=-1;
        }
        if (h==PlayerPtr) h->Production_Status_Changed();
    }
    return 1;
}
}
bool SuperDetonation(const SuperClass& sw,int x,int y,bool direct) noexcept {
    if (!sw.House || !sw.Class || sw.House->IsDefeated || !sw.Firing || !Enabled(YR_B_TRIGGER_PLAN) ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return false;
    const Cell cell(x,y);
    if (!Map.Is_Valid(cell) || !Map.In_Radar(cell)) return false;
    auto point=Map[cell].Center_Coord();
    if (Map[cell].IsUnderBridge) point.Z+=BRIDGE_LEPTON_HEIGHT;
    auto blast=Native(YR_B_TRIGGER_PLAN,0,sw.House);
    blast.kind=YR_B_AFTER_SUPER;
    blast.type_index=sw.Class->HeapID;
    blast.instance=sw.Fetch_ID();
    blast.position={point.X,point.Y,point.Z};
    blast.data.ordnance.weapon=blast.data.ordnance.warhead=-1;
    return Trigger(blast,nullptr,nullptr,{},direct ? YR_B_PLAN_DIRECT : 0);
}
bool SuperPlan(const SuperClass& sw,int x,int y,bool direct,bool after,bool detonated) noexcept {
    if (!sw.House || !sw.Class || sw.House->IsDefeated ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    if (!after && !detonated) SuperDetonation(sw,x,y,direct);
    if (!Enabled(YR_B_SW_PLAN)) return false;
    auto e=Native(YR_B_SW_PLAN,YR_B_CAN_READY_NEW|YR_B_CAN_UNGROUPED,sw.House);
    e.instance=sw.Fetch_ID();
    e.type_index=sw.Class->Fetch_Heap_ID();
    e.kind=(direct ? YR_B_PLAN_DIRECT : 0)|(after ? YR_B_PLAN_AFTER : 0);
    e.position={x,y,0};
    e.data.super_state=State(sw);
    const auto answer=ChooseSuccessors(e,[] { return Random_Double(0.,1.); });
    if (!answer.count) return false;
    // Copy only this provider's bounded reply before a grant can issue
    // DELIVERED or another receipt. No world scan, allocation or child fire.
    YR_BSuccessorV1 rows[32];
    std::memcpy(rows,answer.successors,sizeof(*rows)*answer.count);
    bool applied=false;
    for (unsigned i=0;i<answer.count;++i) {
        const int result=ApplyPlanRow(e,rows[i],after);
        if (result==YR_B_GRANTED) applied=true;
        if (Enabled(YR_B_SW_PLAN_RESULT)) {
            auto receipt=e;
            receipt.stage=YR_B_SW_PLAN_RESULT;
            receipt.data.successor={rows[i],int(i),result};
            Reduce(receipt);
        }
    }
    if (after && applied && sw.House==PlayerPtr && !Session.MultiplayerObserver)
        Notice(*sw.House,YR_B_LINK_NOTICE,&sw,x,y,false);
    return applied;
}
void Successors(const SuperClass& sw,int x,int y,bool direct) noexcept {
    if (!Enabled(YR_B_SUCCESSORS) || !sw.House || !sw.Class || chain.depth>=16 ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return;
    if (!chain.depth) chain.remaining=64;
    auto e=Native(YR_B_SUCCESSORS,0,sw.House);
    e.instance=sw.Fetch_ID(); e.kind=direct;
    e.position={x,y,0}; e.type_index=sw.Class->Fetch_Heap_ID();
    e.data.super_state=State(sw);
    const auto answer=ChooseSuccessors(e,[] { return Random_Double(0.,1.); });
    if (!answer.count) return;
    YR_BSuccessorV1 batch[32];
    std::memcpy(batch,answer.successors,sizeof(*batch)*answer.count);
    chain.parents[chain.depth++]=e.type_index;
    // Visit exactly the ordered actions, never the global SW list.
    // Depth-local ancestor checks allow deliberate sibling repeats.
    for (unsigned i=0;i<answer.count;++i) {
        const auto r=batch[i];
        int result=YR_SIM_BAD_ARGUMENT;
        if (r.action==YR_B_SW_FIRE || r.action==YR_B_SW_STRIKE) {
            bool blocked=!chain.remaining || chain.depth>=16;
            for (int j=0;!blocked && j<chain.depth;++j) blocked=r.index==chain.parents[j];
            if (blocked) result=YR_B_SW_BUSY;
            else {
                --chain.remaining;
                YR_BSuperV1 state{sizeof(state)};
                result=RunSuper(e.owner,r.index,r.action,r.flags,x,y,&state);
            }
        }
        if (Enabled(YR_B_SUCCESSOR_RESULT)) {
            auto receipt=e;
            receipt.stage=YR_B_SUCCESSOR_RESULT;
            receipt.data.successor={r,int(i),result};
            Reduce(receipt);
        }
    }
    --chain.depth;
}
QueueScope::QueueScope(HouseClass* h,unsigned stage,int type,int id,bool sea,bool flag) noexcept
    :house(h),operation(stage),category(type),index(id),naval(sea),option(flag),allowed(true) {
    if (!h || !Enabled(stage) || h->Is_Human_Player()) return;
    auto e=Native(stage,1,h);
    e.data.queue=Economy(*h,stage,type,id,sea,flag);
    allowed=Reduce(e,0,1)!=0;
    if (!allowed && promoting && promoting->owner==h && flag && stage==YR_B_QUEUE_BEGIN &&
        promoting->type && promoting->type->Fetch_Heap_ID()==id && int(promoting->type->Fetch_RTTI())==type)
        promoting->deferred=true;
}
void QueueScope::notify(int result) const noexcept {
    if (!house || !Enabled(YR_B_QUEUE_RESULT) || house->Is_Human_Player()) return;
    auto e=Native(YR_B_QUEUE_RESULT,result,house);
    e.data.queue=Economy(*house,operation,category,index,naval,option);
    Reduce(e);
}
bool HouseDecision(unsigned stage,HouseClass* h,bool value) noexcept {
    if (!h || !Enabled(stage)) return value;
    auto e=Native(stage,value,h);
    e.data.queue=Economy(*h,stage,-1,-1,0,0);
    return Reduce(e,0,1)!=0;
}
int Patrol(TeamClass* team,int arg,bool first,CellClass*& out) noexcept {
    if (!team || arg>=0 || !Enabled(YR_B_PATROL) || !team->Get_Member()) return 0;
    // Only an opted-in negative patrol needs the current highest eligible
    // leader. Membership and eligibility may have changed since last tick.
    auto e=Native(YR_B_PATROL,0,team->House,team->Fetch_A_Leader());
    e.instance=team->Fetch_ID();
    e.data.step={16,arg,first,&cursor,NextMember};
    firstMember=cursor=team->Get_Member();
    const auto reply=Decide(e);
    firstMember=cursor=nullptr;
    if (reply.value==2) {
        // No destination. Only this terminal branch clears individual orders.
        for (auto* unit=team->Get_Member();unit;unit=unit->Member) {
            if (unit->Team==team && unit->IsActive && !unit->IsInLimbo && unit->Strength>0 && unit->TarCom)
                unit->Assign_Target(nullptr);
        }
        return 2;
    }
    if (reply.value!=1 || unsigned(reply.dx)>=MAP_CELL_W || unsigned(reply.dy)>=MAP_CELL_H) return 0;
    const Cell at(reply.dx,reply.dy);
    if (at==CELL_NONE || !Map.Is_Valid(at)) return 0;
    out=&Map[at];
    return 1;
}
int ScriptStep(TeamClass* team,int id,int arg,bool first) noexcept {
    if (!team || !Enabled(YR_B_STEP)) return 0;
    auto e=Native(YR_B_STEP,0,team->House,team->Get_Member());
    e.instance=team->Fetch_ID();
    e.data.step={id,arg,first,&cursor,NextMember};
    firstMember=cursor=team->Get_Member();
    const int result=Reduce(e,0,2);
    firstMember=cursor=nullptr;
    return result;
}
float Pivot(Matrix3D& m,const TechnoClass& u,int offset,float factor,int kind) noexcept {
    if (u.TClass && Enabled(YR_B_PIVOT) && kind>=1 && kind<=5) {
        auto e=Native(YR_B_PIVOT,0,u.House,&u);
        e.instance=u.Fetch_ID();
        e.kind=kind;
        e.type_index=u.TClass->Fetch_Heap_ID();
        e.position={offset,0,0};
        const auto r=Decide(e);
        if (r.value==1) {
            const float scale=float(r.dx)/1000.f;
            const float unit=factor*scale;
            m.Translate(float(r.vx)*unit,float(r.vy)*unit,float(r.vz)*unit);
            return scale;
        }
    }
    m.Translate_X(kind==5 ? float(offset/8) : float(offset)*factor);
    return 1.f;
}
static void PictureView(YR_BEventV1& e,const TechnoClass& t,YR_BPictureV1 base) noexcept {
    const Coord at=t.Get_Coord();
    e.instance=t.Fetch_ID();
    e.position={at.X,at.Y,at.Z};
    auto& v=e.data.picture_view;
    v={base,sizeof(v)};
    v.category=t.Fetch_RTTI();
    v.rank=2-t.Veterancy.Remaining_Levels();
    if (t.IsSelected) v.flags|=YR_B_SELECTED_ART;
    if (t.IsMouseHovering) v.flags|=YR_B_HOVER_ART;
    if (!t.TClass) return;
    if (t.TClass->ConsideredAircraft) v.flags|=YR_B_AIRCRAFT_ART;
    if (t.TClass->IsVoxel) v.flags|=YR_B_VOXEL_ART;
    if ((e.stage!=YR_B_SHADOW && e.stage!=YR_B_PART_SHADOW) ||
        !Rule || t.IsInLimbo || !Map.Is_Valid(at.As_Cell())) return;
    v.altitude=t.Get_Height_AGL();
    v.cruise=Rule->JumpjetCruiseHeight;
    if (t.Is_Foot()) {
        const auto& foot=static_cast<const FootClass&>(t);
        if (JumpjetLocomotionClass::From(foot.Locomotion)) {
            v.flags|=YR_B_JET_ART;
            v.cruise=(std::max)(int(t.TClass->JumpjetHeight),int(LEVEL_LEPTON_H)*2);
        } else if (v.category==RTTI_AIRCRAFT) v.cruise=t.TClass->GetFlightLevel();
    }
    v.flags|=YR_B_ALTITUDE;
}
bool PartShadow(const TechnoClass* t,int part,int layers,int frames,int& layer,int& frame,int* scale) noexcept {
    if (!t || !t->TClass || part<1 || part>2 || layers<=0 || frames<=0 || !Enabled(YR_B_PART_SHADOW)) return false;
    auto e=Native(YR_B_PART_SHADOW,0,t->House,t);
    e.kind=part;
    e.type_index=t->TClass->Fetch_Heap_ID();
    e.data.picture.palette=layer;
    e.data.picture.image=layers;
    e.data.picture.maximum=frames;
    e.data.picture.frame=frame;
    Viewer(e.data.picture,t->House,t);
    PictureView(e,*t,e.data.picture);
    const auto r=Decide(e);
    if (r.value!=1 || unsigned(r.dx)>=unsigned(layers) ||
        unsigned(r.dy<0 ? frame : r.dy)>=unsigned(frames)) return false;
    layer=r.dx;
    if (scale) *scale=r.vx ? int(r.vx) : 1000;
    if (r.dy>=0) frame=r.dy;
    return true;
}
static int ReadSelection(const TechnoClass* t,int original,int count,int frameCount,
    int* layers,int* frames,int capacity,ShadowSelection* storage) noexcept {
    if (!t || !layers || !frames || count<=0 || frameCount<=0 || capacity<=0 || !Enabled(YR_B_SHADOW_LAYERS)) return 0;
    auto e=Native(YR_B_SHADOW_LAYERS,0,t->House,t);
    e.kind=count; e.instance=frameCount;
    e.type_index=t->TClass ? t->TClass->Fetch_Heap_ID() : -1;
    e.data.picture.frame=original;
    const auto choice=Decide(e);
    if (!choice.value || choice.count>unsigned(capacity)) return 0;
    if (!choice.count) return -1;
    // One copy before reentrant drawing. Only overflow lists allocate.
    // For sparse models use a sorted scratch copy of selected indices.
    int local[16];
    std::unique_ptr<int[]> scratch;
    int* keys=local;
    if (choice.count>16) {
        if (storage) {
            layers=new(std::nothrow) int[3ull*choice.count];
            if (!layers) return 0;
            storage->layers=layers;
            storage->frames=frames=layers+choice.count;
            keys=frames+choice.count;
        } else {
            scratch.reset(new(std::nothrow) int[choice.count]);
            if (!scratch) return 0;
            keys=scratch.get();
        }
    }
    for (unsigned i=0;i<choice.count;++i) {
        const auto item=choice.layers[i];
        if (unsigned(item.layer)>=unsigned(count) || item.frame< -1 ||
            (item.frame>=0 && item.frame>=frameCount)) return 0;
        keys[i]=layers[i]=item.layer;
        frames[i]=item.frame;
    }
    std::sort(keys,keys+choice.count);
    if (std::adjacent_find(keys,keys+choice.count)!=keys+choice.count) return 0;
    return int(choice.count);
}
int ShadowSelection::Read(const TechnoClass* t,int original,int count,int frameCount) noexcept {
    if (layers!=local) { delete[] layers; layers=local; frames=local+16; }
    return ReadSelection(t,original,count,frameCount,layers,frames,count,this);
}
int ShadowLayers(const TechnoClass* t,int original,int count,int frameCount,
    int* layers,int* frames,int capacity) noexcept {
    return ReadSelection(t,original,count,frameCount,layers,frames,capacity,nullptr);
}
TechnoTypeClass* UnitArt(const TechnoClass& t,bool water,int frame) noexcept {
    if (!Enabled(YR_B_UNIT_ART) || !t.IsActive || t.IsInLimbo) return nullptr;
    const bool vehicle=t.Fetch_RTTI()==RTTI_UNIT;
    if (!vehicle && t.Fetch_RTTI()!=RTTI_AIRCRAFT) return nullptr;
    const auto* type=static_cast<const TechnoTypeClass*>(t.Class_Of());
    if (!type) return nullptr;
    auto e=Native(YR_B_UNIT_ART,0,t.House,&t);
    if (!e.actor.registration) return nullptr;
    e.kind=vehicle ? YR_TECHNO_UNIT : YR_TECHNO_AIRCRAFT;
    e.instance=t.Fetch_ID();
    e.type_index=type->Fetch_Heap_ID();
    const auto pos=t.Get_Coord();
    e.position={pos.X,pos.Y,pos.Z};
    // The legacy credit helper truncates each addition. Preserve fractions.
    const auto& s=t.Storage;
    const double stored=double(s.Get_Amount(0))+s.Get_Amount(1)+s.Get_Amount(2)+s.Get_Amount(3);
    e.data.unit_art={sizeof(YR_BUnitArtV1),t.Strength,type->MaxStrength,t.Ammo,t.Cargo.How_Many(),
        t.Veterancy.Is_Elite()?2:t.Veterancy.Is_Veteran()?1:0,vehicle && water && !t.IsOnBridge,
        vehicle && t.IsOnBridge,type->IsVoxel,stored};
    const auto r=Decide(e);
    if (!r.value) return nullptr;
    auto resolve=[&](unsigned index)->TechnoTypeClass* {
        TechnoTypeClass* alt=nullptr;
        if (vehicle && index<unsigned(UnitTypes.Count())) alt=UnitTypes[index];
        if (!vehicle && index<unsigned(AircraftTypes.Count())) alt=AircraftTypes[index];
        if (!alt || alt->IsVoxel!=type->IsVoxel) return nullptr;
        if (alt->IsVoxel) {
            const auto& v=alt->Voxel;
            if (!v.VoxLib || !v.MotLib || v.VoxLib->Load_Failed() || v.MotLib->Load_Failed() ||
                !v.VoxLib->Get_Layer_Count() || v.MotLib->Get_Layer_Count()<v.VoxLib->Get_Layer_Count() ||
                !v.MotLib->Get_Frame_Count() || frame>=int(v.MotLib->Get_Frame_Count())) return nullptr;
        } else {
            const auto* art=static_cast<const ShapeSet*>(alt->Get_Image_Data());
            if (!art || !art->Get_Count() || frame>=art->Get_Count()) return nullptr;
        }
        return alt;
    };
    if (auto* alt=resolve(unsigned(r.value)-1)) return alt;
    return r.count ? resolve(r.count-1) : nullptr;
}
YR_BPictureV1 Picture(unsigned stage,const TechnoClass* t,int frame,int brightness,double effect) noexcept {
    static_assert(sizeof(YR_BSHPViewV1)==sizeof(YR_BPictureViewV1) &&
        offsetof(YR_BSHPViewV1,effect)==offsetof(YR_BPictureViewV1,altitude));
    YR_BPictureV1 p{frame,brightness,0,0,1000,1};
    const bool scaled=stage==YR_B_SHP && effect!=1. && std::isfinite(effect) && effect>0.;
    if (scaled) p.scale=ComposePhobosSHPScale(1000,effect);
    if (!Enabled(stage) || !t) return p;
    auto e=Native(stage,frame,t->House,t);
    Viewer(p,t->House,t);
    if (stage==YR_B_SHP) e.kind=ShapePart::Get();
    PictureView(e,*t,p);
    if (scaled) {
        const auto& v=e.data.picture_view;
        e.data.shp_view={v.base,sizeof(YR_BSHPViewV1),v.flags|YR_B_SHP_AE,effect,v.category,v.rank};
    }
    e.type_index=t->TClass ? t->TClass->Fetch_Heap_ID() : -1;
    const auto r=Decide(e);
    if (r.value<0) p.visible=0;
    else p.frame=r.value;
    p.dx=r.dx; p.dy=r.dy;
    p.image=int(r.vz); p.palette=int(r.count);
    if (r.vx) p.scale=int(r.vx);
    if (r.vy) p.brightness=int(r.vy)-1;
    return p;
}
namespace {
struct TimedTrack {
    int track=-1;
    int64_t deadline{};
    uint64_t provider{},generation{};
};
TimedTrack playing;
void EndMusic() noexcept {
    const int track=playing.track;
    playing={};
    if (track>=0 && track==int(Theme.What_Is_Playing()) && Theme.Still_Playing()) Theme.Stop(true);
}
void PlayNotice(const HouseClass&,const YR_BNoticeV1&,uint64_t);
void Notice(const HouseClass& owner,unsigned kind,const SuperClass* sw,int x,int y,bool automatic) noexcept {
    if (!Enabled(YR_B_NOTICE) || !PlayerPtr || !owner.Class || ScenarioInit ||
        (sw && !sw->Class)) return;
    auto e=Native(YR_B_NOTICE,0,&owner);
    if (!e.owner.generation) return;
    e.kind=kind;
    e.type_index=sw ? sw->Class->Fetch_Heap_ID() : int(owner.Class->Side);
    e.instance=sw ? sw->Fetch_ID() : -1;
    e.position={x,y,0};
    const int relation=owner.Is_Player_Control() ? YR_B_SELF :
        owner.Is_Ally(PlayerPtr) ? YR_B_ALLY : YR_B_ENEMY;
    e.data.notice={HouseKey(PlayerPtr),relation,int(owner.Class->Side),int(Session.MultiplayerObserver),
        int(automatic),sw ? sw->Class->Name() : owner.Class->Name()};
    const auto reply=Decide(e);
    if (!reply.value || !reply.notice) return;
    const auto n=*reply.notice;
    PlayNotice(owner,n,0);
}
void PlayNotice(const HouseClass& owner,const YR_BNoticeV1& n,uint64_t provider) {
    if (n.text[0] && Rule && owner.Scheme>=0 && owner.Scheme<ColorSchemes.Count()) {
        wchar_t line[128];
        static_assert(sizeof(line)==sizeof(n.text));
        std::memcpy(line,n.text,sizeof(line));
        Session.Messages.Add_Message(nullptr,0,line,owner.Scheme,
            TextPrintType(TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW),
            int(TICKS_PER_MINUTE*Rule->MessageDelay),true);
    }
    if (n.eva[0]) VoxClass::Play(n.eva,-1,-1);
    if (n.theme[0] && Options.InGameMusic) {
        // Resolve names once per explicit cue, never in the tick callback.
        const auto id=Theme.From_Name(n.theme);
        if (!Theme.TrackAvailable(id) || Theme.Play_Song(id)!=int(id) || !Theme.Still_Playing()) return;
        playing={int(id),n.duration ? int64_t(Frame)+n.duration : INT64_MAX,provider,HouseKey(&owner).generation};
        MusicCleanup()=EndMusic;
    }
}
}
void MusicTick() noexcept {
    if (playing.track>=0 && (int64_t(Frame)>=playing.deadline ||
        (playing.provider && playing.generation!=YR::Common::Scenario().generation))) EndMusic();
    if (!Enabled(YR_B_LOCAL_CUE) || !PlayerPtr || !PlayerPtr->Class || ScenarioInit ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return;
    auto e=Native(YR_B_LOCAL_CUE,0,PlayerPtr);
    e.data.notice={e.owner,YR_B_SELF,int(PlayerPtr->Class->Side),int(Session.MultiplayerObserver),
        0,PlayerPtr->Class->Name()};
    uint64_t provider=0;
    const auto reply=ChooseCue(e,provider);
    if (reply.value==2 && provider && playing.provider==provider) EndMusic();
    if (reply.value==1 && reply.notice) {
        const auto n=*reply.notice;
        PlayNotice(*PlayerPtr,n,provider);
    }
}
void ForgetMusic() noexcept { playing={}; }
void Outcome(const HouseClass& h,bool won) noexcept {
    if (h.Is_Player_Control()) Notice(h,won ? YR_B_WIN : YR_B_LOSS,nullptr,0,0,false);
}
bool SuperBlocked(const SuperClass& sw) noexcept {
    if (sw.EMPPulseHolds>0) return true;
    if (!Enabled(YR_B_SW_BLOCK) || !sw.Class || !sw.House) return false;
    auto e=Native(YR_B_SW_BLOCK,0,sw.House);
    e.instance=sw.Fetch_ID();
    e.type_index=sw.Class->Fetch_Heap_ID();
    e.data.super_state=State(sw);
    return Reduce(e,0,1)!=0;
}
static YR_BEventV1 CannonEvent(unsigned stage,BuildingClass& site,const SuperWeaponTypeClass& type,
    const Cell& cell,const AbstractClass* target,int slot,const WeaponTypeClass* weapon) noexcept {
    auto e=Native(stage,0,site.House,&site,target);
    e.instance=site.Fetch_ID();
    e.type_index=type.Fetch_Heap_ID();
    e.position={cell.X,cell.Y,0};
    e.data.cannon={site.Class->HeapID,slot,weapon ? weapon->Fetch_ID() : -1,type.Powers.Self,type.Powers.Linked};
    return e;
}
WeaponTypeClass* PulseWeapon(BuildingClass& site,const SuperWeaponTypeClass& type,const Cell& cell,
    int phase,int& slot) noexcept {
    if (!site.Class || !site.House || !site.IsActive || site.Strength<=0 || site.IsInLimbo ||
        type.Type!=SUPER_EMPULSE || phase<YR_B_PULSE_CANDIDATE || phase>YR_B_PULSE_FIRE) return nullptr;
    const bool self=type.Powers.Self;
    const bool pending=site.PulseIndex>=0;
    if (pending) {
        // A spent one-shot may already have been withdrawn. Only the original
        // house slot, current target, power and veto matter after commitment.
        const int index=site.PulseIndex;
        if (self || index!=type.HeapID || index>=site.House->SuperWeapon.Count() ||
            site.CurrentMission!=MISSION_MISSILE || site.PulseTarget!=cell ||
            (type.Powers.Cannons.Any() && !type.Powers.Cannons.Contains(site.Class->HeapID))) return nullptr;
        auto* source=site.House->SuperWeapon[index];
        if (!source || source->House!=site.House || source->Class!=&type || SuperBlocked(*source)) return nullptr;
    }
    if (!self && (cell==CELL_NONE || !Map.Is_Valid(cell) || !Map.In_Radar(cell))) return nullptr;
    slot=0;
    if (Enabled(YR_B_PULSE_SLOT)) {
        // One native cell lookup only for listeners. Re-resolve at discharge, never cache an occupant.
        AbstractClass* occupant=self ? static_cast<ObjectClass*>(&site) : Map[cell].Cell_Object();
        auto e=CannonEvent(YR_B_PULSE_SLOT,site,type,cell,occupant,0,nullptr);
        e.kind=phase;
        slot=Reduce(e,INT_MIN,INT_MAX);
        if (slot==YR_B_PULSE_AUTO) slot=site.What_Weapon_Should_I_Use(occupant ? occupant : &Map[cell]);
    }
    if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !site.Is_Valid_Weapon_Index(slot)) return nullptr;
    const auto* data=site.Get_Class_Weapon_Data(slot);
    auto* w=data ? data->Weapon : nullptr;
    if (!w || !w->Bullet || !w->WarheadPtr) return nullptr;
    // Linked fire requires one in-range anchor at queue time, not one per
    // linked site. Recheck range with the actual slot for independent shots.
    if (!self && (!type.Powers.Linked || phase==YR_B_PULSE_CANDIDATE)) {
        const auto& s=type.SW;
        const int distance=site.Distance(cell.As_Coord());
        if (distance<(s.MinRange<0 ? w->MinimumRange : s.MinRange*CELL_LEPTON) ||
            distance>(s.MaxRange<0 ? w->Range : s.MaxRange*CELL_LEPTON)) return nullptr;
    }
    return w;
}
YR_BEventV1 PulseReceipt(BuildingClass& site,const SuperWeaponTypeClass& type,const Cell& cell,int slot,
    const WeaponTypeClass* weapon) noexcept {
    return Enabled(YR_B_PULSE_RESULT) ?
        CannonEvent(YR_B_PULSE_RESULT,site,type,cell,nullptr,slot,weapon) : YR_BEventV1{};
}
void PulseResult(YR_BEventV1& e,int status) noexcept {
    if (!e.stage) return;
    e.kind=status;
    Reduce(e);
}
void EndPulse(BuildingClass& site,int status,int slot,const WeaponTypeClass* weapon) noexcept {
    const int index=site.PulseIndex;
    if (index<0) return;
    const Cell target=site.PulseTarget;
    site.PulseIndex=-1;
    site.PulseTarget=CELL_NONE;
    AresPowers::FinishPulse(site,index);
    if (!Enabled(YR_B_PULSE_RESULT) || !site.Class || !site.House ||
        index>=SuperWeaponTypes.Count() || !SuperWeaponTypes[index]) return;
    auto e=PulseReceipt(site,*SuperWeaponTypes[index],target,slot,weapon);
    PulseResult(e,status);
}
int Launch(const SuperClass& sw,int x,int y,bool automatic,unsigned stage,int value) noexcept {
    if (stage==YR_B_LAUNCH && value && sw.House) Delivery::Launch(sw,x,y,automatic);
    if (stage==YR_B_LAUNCH && sw.House) Notice(*sw.House,YR_B_SUPER_NOTICE,&sw,x,y,automatic);
    if (!Enabled(stage)) return value;
    auto e=Native(stage,value,sw.House);
    e.instance=sw.Fetch_ID();
    e.kind=automatic;
    e.type_index=sw.Class->Fetch_Heap_ID();
    e.position={x,y,0};
    if (stage==YR_B_SW_ELIGIBLE) e.data.eligibility={State(sw),sw.House->Control.TechLevel};
    else if (stage!=YR_B_LAUNCH) e.data.super_state=State(sw);
    return Reduce(e,0,1);
}
