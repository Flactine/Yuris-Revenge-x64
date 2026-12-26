// SPDX-License-Identifier: GPL-3.0-or-later
static_assert(sizeof(YR_BEventV1{}.data.search)<=sizeof(YR_BFlightV1));
static_assert(sizeof(YR_BEventV1{}.data.order_policy)<=sizeof(YR_BFlightV1));
int OrderRule(int kind,const TechnoClass& actor,int original,const AbstractClass* focus,
    const WeaponTypeClass* weapon,int context) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || !actor.House || !actor.TClass || !actor.IsActive ||
        actor.IsInLimbo || actor.DestructionSettled || actor.Strength<=0 ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        kind<YR_B_POLICY_HARVEST || kind>YR_B_POLICY_SCORE) return original;
    auto e=Native(YR_B_ORDER_POLICY,original,actor.House,&actor,focus);
    if (!e.actor.registration) return original;
    const auto* target=focus && focus->Is_Techno() ? static_cast<const TechnoClass*>(focus) : nullptr;
    if (target && (!e.target.registration || !target->IsActive || target->IsInLimbo ||
        target->DestructionSettled || target->Strength<=0)) return original;
    const auto* foot=actor.Is_Foot() ? static_cast<const FootClass*>(&actor) : nullptr;
    const auto pos=focus ? focus->Center_Coord() : actor.As_Coord();
    e.position={pos.X,pos.Y,pos.Z};
    e.kind=kind;
    e.instance=weapon ? weapon->Fetch_ID() : -1;
    e.type_index=actor.TClass->Fetch_Heap_ID();
    e.data.order_policy={actor.TClass->Name(),weapon ? weapon->Name() : nullptr,
        int(actor.CurrentMission),int(actor.MissionQueue),int(actor.House->Is_Human_Player()),
        foot && foot->Team,foot && foot->IsFiring,foot && foot->NavCom,
        focus ? int(focus->Fetch_RTTI()) : -1,context,target ? target->EstimatedHealth : 0,
        target ? target->Strength : 0,target && target->IsMindControlled(),actor.Arm.Value(),
        actor.BurstIndex,weapon && weapon->Bullet ? weapon->Bullet->Name() : nullptr};
    const int high=kind==YR_B_POLICY_SCORE ? INT_MAX :
        (kind==YR_B_POLICY_HARVEST || kind==YR_B_POLICY_WALL) ? 2 : kind==YR_B_POLICY_PASSES ? INT16_MAX :
        kind==YR_B_POLICY_DELAY ? INT_MAX/2 :
        (kind==YR_B_POLICY_STRAY || kind==YR_B_POLICY_MIN_RANGE || kind==YR_B_POLICY_MAX_RANGE)
            ? MAP_CELL_W*CELL_LEPTON :
        kind==YR_B_POLICY_BERZERK ? int(MISSION_COUNT)-1 : 1;
    return Reduce(e,kind==YR_B_POLICY_PASSES ? 1 : 0,high);
}

static bool SameOrderActor(const YR_BEventV1& snapshot,const TechnoClass& actor) noexcept {
    const TechnoClass* p=nullptr;
    return TechnoRefs::ResolveRef(&snapshot.actor,YR_TECHNO_ANY_TYPE,p)==YR_TECHNO_OK &&
        p==&actor && actor.House==House(snapshot.owner) && actor.IsActive && !actor.IsInLimbo &&
        actor.Strength>0 && !actor.DestructionSettled;
}
bool GuardPoint(const TechnoClass& actor,const AbstractClass& focus,YR_BPointV1& out) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || !focus.Is_Foot() || actor.SpawnOwner==&focus ||
        !OrderRule(YR_B_POLICY_FOLLOW_SELF,actor,0,&focus)) return false;
    const auto& foot=static_cast<const FootClass&>(focus);
    if (!foot.Locomotion) return false;
    try {
        IPersistPtr persist(foot.Locomotion);
        CLSID cls{};
        if (!persist || FAILED(persist->GetClassID(&cls))) return false;
        if (!UnitRule(YR_B_RULE_GUARD_FOCUS,actor,&foot,cls==CLSID_JumpjetLocomotion,0,1)) return false;
    } catch (...) { return false; }
    const auto p=foot.As_Coord();
    if (!YR::Common::Space::Lookup(Map,p)) return false;
    const Coord center(p.As_Cell(),p.Z);
    out={center.X,center.Y,center.Z};
    return true;
}
bool BeginFrenzy(TechnoClass& actor) noexcept {
    if (!actor.Berzerk || ReadOnlyScope::Active()) return false;
    const int chosen=OrderRule(YR_B_POLICY_BERZERK,actor,-1);
    if (chosen<0 || !YR::Common::Orders::Accepts(actor,MissionType(chosen))) return false;
    if (actor.Is_Foot() && static_cast<FootClass&>(actor).NavCom &&
        UnitRule(YR_B_RULE_FRENZY_NAV,actor,nullptr,1,0,1,chosen)) {
        auto& foot=static_cast<FootClass&>(actor);
        if (!foot.Locomotion) return false;
        const auto snapshot=Native(YR_B_ORDER_POLICY,0,actor.House,&actor);
        actor.Assign_Destination(nullptr,true);
        if (!SameOrderActor(snapshot,actor)) return true;
    }
    actor.QueueMission(MissionType(chosen),false);
    return true;
}
int Rescan(TechnoClass& actor,int reason) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || ReadOnlyScope::Active() || !actor.TClass ||
        !actor.House || !actor.House->Is_Human_Player() || actor.IsALoaner || actor.SpawnOwner ||
        actor.PlanningToken || actor.Is_Immobilized() || actor.Deactivated ||
        reason<YR_B_SCAN_STOP || reason>YR_B_SCAN_PREDICTED) return -1;
    const bool skipped=((reason==YR_B_SCAN_MOVE || reason==YR_B_SCAN_HARVEST) &&
        (!actor.TClass->OpportunityFire || actor.CurrentMission==MISSION_ATTACK ||
         actor.CurrentMission==MISSION_GUARD_AREA)) ||
        (reason==YR_B_SCAN_ATTACK_LOST && !actor.MegaMissionIsAttackMove());
    if (skipped && !UnitRule(YR_B_RULE_RESCAN_GATE,actor,nullptr,0,0,1,
                             reason,int(actor.CurrentMission))) return -1;
    if (reason==YR_B_SCAN_SITE_LOST && actor.Fetch_RTTI()!=RTTI_BUILDING) return -1;
    if (!OrderRule(YR_B_POLICY_RESCAN,actor,0,nullptr,nullptr,reason)) return -1;
    const bool area=actor.CurrentMission==MISSION_GUARD_AREA;
    const auto* focus=area ? actor.Fetch_Archive_Target() : nullptr;
    const auto snapshot=Native(YR_B_ORDER_POLICY,0,actor.House,&actor);
    actor.ShouldLoseTargetNow=true;
    const bool found=actor.Target_Something_Nearby(focus ? focus->As_Coord() : actor.As_Coord(),
        area ? THREAT_AREA : THREAT_RANGE);
    if (!SameOrderActor(snapshot,actor)) return 0;
    actor.ShouldLoseTargetNow=found;
    // A failed reactive scan must not leave an old delayed acquisition clock.
    if (reason==YR_B_SCAN_DAMAGED && !found && !actor.TarCom) actor.TargetingTimer=0;
    return int(found);
}
bool ReleaseDepleted(TechnoClass& actor,AbstractClass* focus,const WeaponTypeClass& gun) noexcept {
    if (!focus || focus!=actor.TarCom || !focus->Is_Techno() || ReadOnlyScope::Active() ||
        !actor.TClass || actor.TClass->VHPScan!=2 || static_cast<TechnoClass*>(focus)->EstimatedHealth>0 ||
        !OrderRule(YR_B_POLICY_DROP,actor,0,focus,&gun)) return false;
    const auto snapshot=Native(YR_B_ORDER_POLICY,0,actor.House,&actor);
    actor.Assign_Target(nullptr);
    if (SameOrderActor(snapshot,actor) && !actor.TarCom)
        Rescan(actor,YR_B_SCAN_PREDICTED);
    return true;
}
int WallRule(const TechnoClass& actor,const CellClass* tile,const WeaponTypeClass* w,int native) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || !actor.House) return native;
    if (!tile) return OrderRule(YR_B_POLICY_WALL,actor,native,nullptr,nullptr,-2);
    if (!w || !w->WarheadPtr || !w->WarheadPtr->IsWallDestroyer ||
        (w->Bullet && !w->Bullet->IsAntiGround)) return 0;
    if (tile->Owner!=HOUSE_NONE && (unsigned(tile->Owner)>=unsigned(Houses.Count()) ||
        !Houses[tile->Owner] || actor.House->Is_Ally(Houses[tile->Owner]))) return 0;
    return OrderRule(YR_B_POLICY_WALL,actor,native,tile,w,int(tile->Owner));
}
int RearmRange(const TechnoClass& actor,const WeaponTypeClass& w,const AbstractClass* target,
    int native,bool minimum) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || actor.Transporter ||
        (actor.Fetch_RTTI()!=RTTI_INFANTRY && actor.Fetch_RTTI()!=RTTI_UNIT)) return native;
    const auto* manager=actor.SpawnManager;
    const bool waiting=actor.Arm.Value()<=0;
    if (waiting && (!manager || manager->Owner!=&actor || manager->Status!=2)) return native;
    const int value=OrderRule(minimum ? YR_B_POLICY_MIN_RANGE : YR_B_POLICY_MAX_RANGE,actor,
        native,target ? target : actor.TarCom,&w,waiting);
    if (value==native || !waiting) return value;
    // Only for a modified range during carrier cooldown with no active ROF.
    // Native spawn nodes own the transition state. No separate aggregate would
    // stay correct without tracking every launch, abort, return and load.
    for (int i=0;i<manager->SpawnedNodes.Count();++i) {
        const auto* node=manager->SpawnedNodes[i];
        if (!node || node->Status==SPAWN_TAKEOFF || node->Status==SPAWN_RETURNING) return native;
    }
    return value;
}
bool GuardHarvester(TechnoClass& actor) noexcept {
    if (!actor.House || !actor.House->Is_Human_Player()) return false;
    const int mode=OrderRule(YR_B_POLICY_HARVEST,actor,0);
    return mode==1 || (mode==2 && actor.Target_Something_Nearby(actor.PositionCoord,THREAT_AREA));
}
bool ReturnToGuard(const FootClass& actor,const AbstractClass* focus,int native) noexcept {
    if (!focus) return false;
    if ((actor.IsFiring || actor.NavCom) && OrderRule(YR_B_POLICY_PURSUIT,actor,1,focus)) return false;
    return actor.Distance(focus)>OrderRule(YR_B_POLICY_STRAY,actor,native,focus);
}
bool FriendlyWeapon(const TechnoClass& actor,const TechnoClass& target,bool cursor,bool original,
    const WeaponTypeClass* selected) noexcept {
    if (!Enabled(YR_B_ORDER_POLICY) || !actor.IsActive || actor.IsInLimbo || actor.Strength<=0 ||
        actor.DestructionSettled || !actor.TClass || !target.TClass || !actor.House || !target.House || !actor.House->Is_Ally(&target) ||
        !target.IsActive || target.IsInLimbo || target.Strength<=0 || target.DestructionSettled) return original;
    if (!selected) {
        const auto slot=actor.What_Weapon_Should_I_Use(const_cast<TechnoClass*>(&target));
        if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !actor.Is_Valid_Weapon_Index(slot)) return original;
        const auto* data=actor.Get_Class_Weapon_Data(slot);
        if (!data || !data->Weapon) return original;
        selected=data->Weapon;
    }
    return OrderRule(cursor ? YR_B_POLICY_CURSOR : YR_B_POLICY_FRIENDLY,actor,original,&target,selected)!=0;
}

static bool BelowVisible(const TechnoClass& actor,const TechnoClass& target) noexcept {
    if (!actor.House || !target.House || &actor==&target || !target.Is_Foot() ||
        target.Layer!=LAYER_UNDERGROUND || !target.IsActive || target.IsDown || target.IsInLimbo ||
        target.IsInTransport || target.Strength<=0 || target.IsSinking || target.DestructionSettled ||
        !static_cast<const FootClass&>(target).Locomotion ||
        target.In_Which_Layer()!=LAYER_UNDERGROUND) return false;
    const auto* tile=YR::Common::Space::Lookup(Map,target.Center_Coord());
    return tile && (actor.House==target.House ||
        (unsigned(actor.House->HeapID)<std::size(tile->SensorsOfHouses) && tile->Is_Sensed(actor.House->HeapID)));
}
bool BelowAllowed(const TechnoClass& actor,const TechnoClass& target,const WeaponTypeClass* weapon) noexcept {
    return weapon && weapon->Bullet && Enabled(YR_B_ORDER_POLICY) && BelowVisible(actor,target) &&
        OrderRule(YR_B_POLICY_BELOW,actor,0,&target,weapon);
}
void BelowTargets(TechnoClass& scanner,int method,int mask,int range,bool onlyEnemy,bool controlled,
    const ObjectClass*& best,int& score) noexcept {
    auto& layer=DisplayClass::Layer[LAYER_UNDERGROUND];
    if (!layer.Count() || ReadOnlyScope::Active() || !(method&(THREAT_RANGE|THREAT_AREA))) return;
    const int active=scanner.TClass->HasMultipleTurrets() && !scanner.TClass->IsGattling ?
        (scanner.CurrentWeaponNumber<0 ? 0 : scanner.CurrentWeaponNumber) :
        scanner.TClass->IsGattling ? scanner.CurrentGattlingStage*2 : 0;
    const auto armed=[&](int slot) {
        if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !scanner.Is_Valid_Weapon_Index(slot)) return false;
        const auto* data=scanner.Get_Class_Weapon_Data(slot);
        return data && data->Weapon && OrderRule(YR_B_POLICY_SCAN_BELOW,scanner,0,nullptr,data->Weapon,method);
    };
    if (!armed(active) && ((scanner.TClass->HasMultipleTurrets() && !scanner.TClass->IsGattling) ||
        !armed(active+1))) return;
    mask|=(1<<RTTI_INFANTRY)|(1<<RTTI_UNIT)|(1<<RTTI_AIRCRAFT);
    // Repair weapons use native ally qualification even without AttackFriendlies.
    const bool nativeAlly=scanner.Berzerk || controlled || scanner.Combat_Damage(-1)<0;
    // Only the native tunnel layer on opted-in acquisition ticks. Its members
    // have no surface occupier. Duplicating it into cell buckets would require
    // updates on every hidden move, transition, removal and load.
    for (int i=0;i<layer.Count();++i) {
        auto* obj=layer[i];
        if (!obj || !obj->Is_Foot()) continue;
        auto* t=static_cast<TechnoClass*>(obj);
        if (!t->TClass || !t->IsInPlayfield || !BelowVisible(scanner,*t) ||
            (onlyEnemy && t->House->HeapID!=scanner.House->Enemy)) continue;
        if (scanner.House->Is_Ally(t)) {
            if (!nativeAlly && !FriendlyWeapon(scanner,*t,false,scanner.TClass->AttackFriendlies))
                continue;
        } else if (method&THREAT_ALLIES) continue;
        int value=0;
        if (!scanner.CanAutoTargetObject(ThreatType(method),mask,range,t,value,-1,COORD_NONE)) continue;
        if (scanner.TClass->DistributedFire) {
            scanner.CurrentTargets.Add(t);
            scanner.CurrentTargetThreatValues.Add(value);
        }
        if (value>score) { best=t; score=value; }
    }
}
static YR_BEventV1 SearchEvent(const TechnoClass& a,const TechnoClass* t,const WeaponTypeClass* w,
    int kind,int original) noexcept {
    auto e=Native(YR_B_SEARCH,original,a.House,&a,t);
    e.kind=kind;
    e.type_index=w ? w->Fetch_ID() : -1;
    auto& s=e.data.search;
    s.type_name=a.TClass->Name();
    s.weapon_name=w ? w->Name() : nullptr;
    s.mission=int(a.CurrentMission);
    s.configured=a.TClass->ThreatRange;
    s.slot=s.reverse_slot=s.in_range=s.reverse_error=s.zone=s.target_zone=-1;
    return e;
}
int SearchRange(const TechnoClass& a,int control,int native,int dynamic) noexcept {
    if (!Enabled(YR_B_SEARCH) || !a.TClass || unsigned(control)>2) return native;
    auto e=SearchEvent(a,nullptr,nullptr,YR_B_SEARCH_RANGE,native);
    e.instance=control;
    if (dynamic>=0) { e.kind=YR_B_SEARCH_RANGE_RAW; e.data.search.distance=dynamic; }
    return e.actor.registration ? Reduce(e,0,MAP_CELL_W*CELL_LEPTON) : native;
}
bool SearchZone(const TechnoClass& a,const TechnoClass& t,const WeaponTypeClass* w,int zone,int candidate) noexcept {
    if (zone==-1 || zone==candidate) return true;
    if (!Enabled(YR_B_SEARCH) || !a.TClass) return false;
    auto e=SearchEvent(a,&t,w,YR_B_SEARCH_ZONE,0);
    if (!e.actor.registration || !e.target.registration) return false;
    e.data.search.zone=zone;
    e.data.search.target_zone=candidate;
    const int mode=Reduce(e,0,2);
    if (mode!=2) return mode==1;
    if (!TacticalMap || !w || w->Range<0) return false;
    // Only a DLL-requested cross-zone candidate needs the native bounded
    // placement search (radius <32). Terrain, occupation and bridges change
    // independently, so a persistent per-pair cache would go stale.
    const auto speed=a.TClass->Speed;
    const auto spot=Map.Nearby_Location(t.Get_Cell(),speed,-1,a.TClass->MZone,false,
        Point2D(1,1),true,false,false,speed!=SPEED_FLOAT);
    if (spot==CELL_NONE || !Map.In_Local_Radar(spot)) return false;
    const auto& cell=Map[spot];
    auto from=cell.Center_Coord();
    if (cell.IsUnderBridge) from.Z+=BRIDGE_LEPTON_HEIGHT;
    return from.Distance_To(t.Center_Coord())<=w->Range;
}
int SearchScore(const TechnoClass& a,const TechnoClass& t,const WeaponTypeClass* w,int slot,int reverse,
    int base,bool final) noexcept {
    if (!Enabled(YR_B_SEARCH) || !a.TClass || !t.TClass) return base;
    auto e=SearchEvent(a,&t,w,final ? YR_B_SEARCH_FINAL : YR_B_SEARCH_REQUEST,final ? base : 0);
    if (!e.actor.registration || !e.target.registration) return base;
    auto& s=e.data.search;
    s.slot=slot;
    s.reverse_slot=reverse;
    s.turret=a.Is_Turret_Equipped();
    s.building=t.Fetch_RTTI()==RTTI_BUILDING;
    const int flags=final ? 1 : Reduce(e,0,7);
    if (!flags) return base;
    const auto point=t.Center_Coord();
    e.position={point.X,point.Y,point.Z};
    s.bearing=a.Direction(point).As_Int()&65535;
    s.primary=a.PrimaryFacing.Current().As_Int()&65535;
    s.secondary=a.SecondaryFacing.Current().As_Int()&65535;
    s.distance=a.Center_Coord().Distance_To(point);
    if (final) return Reduce(e,0,INT_MAX);
    if (flags&2) s.reverse_error=reverse<0 ? -2 :
        int(t.Can_Fire(const_cast<TechnoClass*>(&a),reverse,true));
    if (flags&4) s.in_range=w && slot>=0 && a.In_Range(const_cast<TechnoClass*>(&t),slot);
    e.kind=YR_B_SEARCH_BONUS;
    return Reduce(e,-INT_MAX,INT_MAX);
}

static double ConfiguredSearchBonus(const TechnoClass& a,const TechnoClass& t,const WeaponTypeClass* w,
    int slot,int reverse,double base) noexcept {
    if (!Enabled(YR_B_SEARCH) || !a.TClass || !t.TClass) return base;
    auto e=SearchEvent(a,&t,w,YR_B_SEARCH_REQUEST,0);
    if (!e.actor.registration || !e.target.registration) return base;
    auto& q=e.data.search;
    q.slot=slot;q.reverse_slot=reverse;q.turret=a.Is_Turret_Equipped();
    q.building=t.Fetch_RTTI()==RTTI_BUILDING;
    const int flags=Reduce(e,0,7);
    if (!flags) return base;
    const auto point=t.Center_Coord();e.position={point.X,point.Y,point.Z};
    q.bearing=a.Direction(point).As_Int()&65535;
    q.primary=a.PrimaryFacing.Current().As_Int()&65535;
    q.secondary=a.SecondaryFacing.Current().As_Int()&65535;
    q.distance=a.Center_Coord().Distance_To(point);
    if (flags&2) q.reverse_error=reverse<0 ? -2 : int(t.Can_Fire(const_cast<TechnoClass*>(&a),reverse,true));
    if (flags&4) q.in_range=w && slot>=0 && a.In_Range(const_cast<TechnoClass*>(&t),slot);
    e.kind=YR_B_SEARCH_BONUS_REAL;
    e.instance=a.ExtraThreatLastValid ? t.Get_Coord().Distance_To(a.ExtraThreatLastPoint) : -1;
    q.native_score=base;
    const auto reply=Decide(e);
    if (reply.value==1 && std::isfinite(reply.vx)) return reply.vx;
    return std::clamp(base+SearchScore(a,t,w,slot,reverse,0,false),double(INT_MIN),double(INT_MAX));
}

double SearchBonus(const TechnoClass& a,const TechnoClass& t,const WeaponTypeClass* w,
    int slot,int reverse,double base) noexcept {
    const double score=ConfiguredSearchBonus(a,t,w,slot,reverse,base);
    if (!Enabled(YR_B_EXTRA_THREAT) || !a.TClass || !t.TClass) return score;
    auto e=Native(YR_B_EXTRA_THREAT,0,a.House,&a,&t);
    if (!e.actor.registration || !e.target.registration) return score;
    e.data.search.native_score=score;
    const auto reply=Decide(e);
    return reply.value==1 ? reply.vx : score;
}
