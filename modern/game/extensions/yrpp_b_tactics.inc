// SPDX-License-Identifier: GPL-3.0-or-later
// DLL chooses one nearby leader and counts assignments on confirmed receipts.
// Host never walks the map or keeps an additional follower list.
bool FollowRoute(FootClass& unit) noexcept {
    if (!Enabled(YR_B_FOLLOW_ROUTE) || ReadOnlyScope::Active() ||
        !YR::Common::OnSimulationThread() || YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        !unit.MegaMissionIsAttackMove() || !YR::Common::Orders::CanOrder(unit) ||
        !unit.IsActive || unit.IsInTransport || !unit.Locomotion || unit.DriverKilled ||
        unit.Deactivated || unit.IsSinking || unit.IsBeingWarpedOut() || unit.Strength<=0 ||
        (unit.CurrentMission!=MISSION_MOVE && unit.CurrentMission!=MISSION_ATTACK)) return false;
    AbstractClass* goal=unit.MegaDestination ? unit.MegaDestination : unit.MegaTarget;
    if (!goal || unit.SpeedHeld || unit.BunkerLinkedItem || unit.IsAttackedByLocomotor ||
        unit.LocomotorTarget || unit.InOpenToppedTransport || unit.Movement_Blocked(false)) return false;
    auto e=Native(YR_B_FOLLOW_ROUTE,0,unit.House,&unit,goal);
    if (!e.actor.registration) return false;
    const bool technoGoal=goal->Is_Techno();
    if (technoGoal) {
        const auto* object=Live(&e.target);
        if (!object || !YR::Common::Orders::CanOrder(*object) || object->Strength<=0) return false;
    }
    const auto pos=unit.As_Coord(),end=goal->Center_Coord();
    e.position={end.X,end.Y,end.Z};
    e.type_index=unit.TClass->Fetch_Heap_ID();
    e.data.route={unit.TClass->Name(),{pos.X,pos.Y,pos.Z},int(unit.CurrentMission),int(unit.MissionQueue),
        unit.CaptureManager && unit.CaptureManager->CannotControlAnyMore(),int(unit.In_Air()),int(goal->Fetch_RTTI()),unit.Threat_Range(2)};
    auto* const savedDestination=unit.MegaDestination;
    auto* const savedTarget=unit.MegaTarget;
    const auto r=Decide(e);
    if (unit.CurrentMission!=e.data.route.mission || unit.MissionQueue!=e.data.route.queued ||
        unit.MegaDestination!=savedDestination || unit.MegaTarget!=savedTarget) return true;
    if (!r.value) return false;
    auto* leader=r.value==1 ? Live(&r.target) : nullptr;
    auto valid=[&]() {
        return Live(&e.actor)==&unit && House(e.owner)==unit.House && unit.MegaMissionIsAttackMove() &&
            unit.IsActive && !unit.IsInLimbo && !unit.DestructionSettled && unit.Strength>0 &&
            !unit.Deactivated && !unit.DriverKilled && !unit.IsInTransport &&
            unit.MegaDestination==savedDestination && unit.MegaTarget==savedTarget &&
            (unit.MegaDestination ? unit.MegaDestination : unit.MegaTarget)==goal &&
            (!technoGoal || Live(&e.target)==goal) &&
            // Assign_Destination queries the moving destination's Head_To_Coord.
            ((r.value==2 && (!goal->Is_Foot() || static_cast<FootClass*>(goal)->Locomotion)) ||
             (leader && leader!=&unit && Live(&r.target)==leader &&
             leader->Is_Foot() && static_cast<FootClass*>(leader)->Locomotion &&
             leader->House==unit.House && leader->MegaMissionIsAttackMove() &&
             leader->IsActive && !leader->IsInTransport && !leader->IsSinking && !leader->IsBeingWarpedOut() &&
             !leader->IsInLimbo && !leader->DestructionSettled && leader->Strength>0 &&
             YR::Common::Orders::Accepts(unit,MISSION_GUARD_AREA)));
    };
    bool committed=false;
    if (valid()) {
        AbstractClass* next=leader ? static_cast<AbstractClass*>(leader) :
            (savedTarget ? savedTarget : savedDestination);
        unit.Assign_Destination(next,false);
        if (valid() && unit.NavCom==next) {
            if (leader) {
                unit.Assign_Archive_Target(leader);
                unit.QueueMission(MISSION_GUARD_AREA,true);
            }
            if (valid() && (!leader || (unit.ArchiveTarget==leader &&
                (unit.MissionQueue==MISSION_GUARD_AREA || unit.CurrentMission==MISSION_GUARD_AREA)))) {
                if (leader) static_cast<FootClass*>(leader)->AttackMoveFollowerPressure+=
                    unit.Fetch_RTTI()==RTTI_INFANTRY ? 1 : 3;
                unit.ClearMegaMissionData();
                committed=true;
            }
        }
    }
    e.stage=YR_B_FOLLOW_RESULT;
    e.kind=r.value;
    e.target=r.value==1 ? r.target : YR_TechnoRefV1{};
    e.original=e.current=committed;
    e.data.route.type_name=nullptr;
    Reduce(e,0,1);
    return committed || Live(&e.actor)!=&unit || House(e.owner)!=unit.House || !unit.MegaMissionIsAttackMove();
}
// Included after the native reference adapters. Never retain a script or team.
namespace {
int OrderId(const AbstractClass* obj) noexcept { return obj ? obj->Fetch_ID() : -1; }
bool CanDirect(const TechnoClass* t) noexcept {
    return t && t->IsActive && t->Strength>0 && YR::Common::Orders::CanOrder(*t);
}
// One synchronous, authorized pair. A module maintains its reverse links
// from TARGET_WRITE and effect events. No tick scan or host-side lease table.
int32_t __cdecl OverrideTarget(uint64_t token,uint32_t operation,
    const YR_TechnoRefV1* actor,YR_BHouseV1 owner,const YR_TechnoRefV1* target,YR_BHouseV1 other) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!actor || !target || (operation!=YR_B_OVERRIDE_ATTACK && operation!=YR_B_RELEASE_ATTACK))
        return YR_SIM_BAD_ARGUMENT;
    const auto self=*actor,aim=*target;
    auto* unit=Live(&self);
    auto* source=Live(&aim);
    if (!CanDirect(unit) || !source || unit->House!=House(owner) || !source->House ||
        source->House!=House(other)) return YR_SIM_EXPIRED;
    if (source==unit || unit->DestructionSettled || unit->CurrentMission==MISSION_DECONSTRUCTION ||
        unit->MissionQueue==MISSION_DECONSTRUCTION || unit->CurrentMission==MISSION_CONSTRUCTION ||
        unit->MissionQueue==MISSION_CONSTRUCTION) return YR_SIM_REJECTED;
    const bool same=unit->TarCom==source && unit->CurrentMission==MISSION_ATTACK;
    ReadOnlyScope guard;
    if (operation==YR_B_RELEASE_ATTACK) {
        if (!same) return YR_SIM_EXPIRED;
        unit->Assign_Target(nullptr);
    } else {
        const auto eligible=[](const TechnoClass& t) {
            return !t.IsInTransport && !t.IsSinking && !t.IsBeingWarpedOut() &&
                !t.DestructionSettled && t.Layer!=LAYER_UNDERGROUND;
        };
        if (same || !CanDirect(source) || !eligible(*unit) || !eligible(*source) || unit->DriverKilled ||
            !YR::Common::Orders::Accepts(*unit,MISSION_ATTACK)) return YR_SIM_REJECTED;
        unit->Override_Mission(MISSION_ATTACK,source,nullptr);
    }
    if (Live(&self)!=unit || unit->House!=House(owner) || !CanDirect(unit)) return YR_SIM_EXPIRED;
    if (operation==YR_B_RELEASE_ATTACK) return !unit->TarCom ? YR_SIM_SAMPLED : YR_SIM_REJECTED;
    if (Live(&aim)!=source || source->House!=House(other) || !CanDirect(source)) return YR_SIM_EXPIRED;
    return unit->TarCom==source && unit->CurrentMission==MISSION_ATTACK ? YR_SIM_SAMPLED : YR_SIM_REJECTED;
}
int32_t __cdecl InterceptOrder(uint64_t token,const YR_TechnoRefV1* actor,YR_BHouseV1 owner,
    const YR_ObjectRefV1* projectile,YR_BHouseV1 other,int32_t release) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!actor || !projectile || projectile->kind!=YR_REF_BULLET || unsigned(release)>1)
        return YR_SIM_BAD_ARGUMENT;
    const auto ref=*actor;
    const auto key=*projectile;
    auto* unit=Live(&ref);
    auto* shot=const_cast<BulletClass*>(static_cast<const BulletClass*>(References::Resolve(key)));
    const auto valid=[&]() {
        if (Live(&ref)!=unit || !CanDirect(unit) || !unit->House || unit->House!=House(owner) ||
            !shot || References::Resolve(key)!=shot || !shot->Class || !shot->IsActive || shot->IsInLimbo)
            return false;
        const auto* current=shot->Firing_Owner();
        return current ? current==House(other) : other.slot==-1 && other.id==-1 &&
            YR::Common::Scenario().Accepts(other.generation);
    };
    if (!valid()) return YR_SIM_EXPIRED;
    ReadOnlyScope guard;
    if (release) {
        if (unit->TarCom!=shot || unit->CurrentMission!=MISSION_ATTACK) return YR_SIM_EXPIRED;
        unit->Assign_Target(nullptr);
    } else {
        if (unit->TarCom || unit->MissionQueue!=MISSION_NONE || unit->DriverKilled ||
            unit->DestructionSettled || unit->IsInTransport || unit->IsSinking || unit->IsBeingWarpedOut() ||
            (unit->CurrentMission!=MISSION_GUARD && unit->CurrentMission!=MISSION_GUARD_AREA) ||
            !YR::Common::Orders::Accepts(*unit,MISSION_ATTACK)) return YR_SIM_REJECTED;
        unit->Override_Mission(MISSION_ATTACK,shot,nullptr);
    }
    if (!valid()) return YR_SIM_EXPIRED;
    const bool ok=release ? !unit->TarCom : unit->TarCom==shot && unit->CurrentMission==MISSION_ATTACK;
    return ok ? YR_SIM_SAMPLED : YR_SIM_REJECTED;
}
bool ZonesReady(MZoneType mode) noexcept {
    return unsigned(mode)<MZONE_COUNT && Map.CellZoneCount>0 && Map.CellZones &&
        Map.CellSubzones && Map.Zones[mode];
}
int32_t __cdecl Approach(const YR_TechnoRefV1* actor,int32_t x,int32_t y,int32_t layer,
    int32_t search,YR_BApproachV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread() ||
        unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || unsigned(layer)>1 ||
        unsigned(search)>1 || (search && !TacticalMap)) return 0;
    auto* u=Live(actor);
    if (!CanDirect(u) || !u->Is_Foot() || !u->TClass || u->Fetch_RTTI()==RTTI_AIRCRAFT) return 0;
    const auto speed=u->TClass->Speed;
    const auto mode=u->TClass->MZone;
    if (!ZonesReady(mode) || unsigned(speed)>=SPEED_COUNT) return 0;
    const auto source=u->PositionCoord.As_Cell();
    const Cell dest(x,y);
    if (!Map.Is_Valid(source) || !Map.Is_Valid(dest) || (layer && !Map[dest].IsBridgeTraversable)) return 0;
    ReadOnlyScope guard;
    YR_BApproachV1 result{sizeof(result),int(mode),int(speed),Map.Get_Cell_Zone(&source,mode,u->IsOnBridge),
        Map.Get_Cell_Zone(&dest,mode,layer!=0)};
    result.clear=Map[dest].Is_Clear_To_Move(speed,false,false,-1,mode,-1,layer!=0);
    if (search) {
        // Same native bounded nearest-cell search as other movement orders.
        // Only callers explicitly requesting a firing position pay for it.
        const Cell approachCell=Map.Nearby_Location(dest,speed,-1,mode,false,Point2D(1,1),
            true,false,false,speed!=SPEED_FLOAT);
        if (approachCell!=CELL_NONE && Map.Is_Valid(approachCell)) {
            const auto c=approachCell.As_Coord();
            result.position={c.X,c.Y,Map.Get_Height_GL(c)+(Map[approachCell].IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0)};
            result.found=1;
        }
    }
    *out=result;
    return 1;
}
int32_t __cdecl Tactics(const YR_TechnoRefV1* actor,const YR_TechnoRefV1* target,
    uint32_t probes,int slot,YR_BTacticsV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread() ||
        probes>31 || ((probes&YR_B_PROBE_BRIDGE) &&
        (!(probes&YR_B_PROBE_ENTRY) || out->struct_size<sizeof(YR_BResponderV1))) || ((probes&YR_B_PROBE_RANGE) && !(probes&YR_B_PROBE_WEAPON)) ||
        slot< -1 || slot>=TechnoTypeClass::MAX_WEAPONS || (probes && !target)) return 0;
    auto* unit=Live(actor);
    auto* t=Live(target);
    if (!CanDirect(unit) || !unit->Is_Foot() || (target && (!CanDirect(t) || t==unit))) return 0;
    ReadOnlyScope guard;
    auto* f=static_cast<FootClass*>(unit);
    const auto* team=f->Team;
    const auto* script=team ? team->Script : nullptr;
    YR_BTacticsV1 q{sizeof(q)};
    q.tick=Frame;
    q.owner=HouseKey(f->House);
    q.opponent=HouseKey(t ? t->House : nullptr);
    q.unit_id=OrderId(f); q.opponent_id=OrderId(t);
    q.current=f->CurrentMission; q.queued=f->MissionQueue; q.started=f->CurrentMissionStartTime;
    q.target_id=OrderId(f->TarCom); q.destination_id=OrderId(f->NavCom);
    q.team=OrderId(team); q.script=OrderId(script);
    q.line=script ? script->Current_Line() : -1;
    q.step_done=team && team->IsNextMission;
    q.focus_id=q.mission_target_id=-1;
    if (team) {
        q.focus=Ref(team->Target); q.focus_id=OrderId(team->Target);
        q.mission_target=Ref(team->MissionTarget); q.mission_target_id=OrderId(team->MissionTarget);
    }
    q.recruited_allowed=f->Is_Recruitable(f->House);
    q.initiated=f->IsInitiated;
    q.transported=f->Transporter!=nullptr;
    q.controlled=f->IsMindControlled();
    q.disabled=f->Deactivated || f->Is_Immobilized() || f->DriverKilled;
    q.same_zone=q.capture=q.occupy=q.occupants=q.capacity=q.slot=-1;
    if (probes && (!f->Get_Cell_Ptr() || !t->Get_Cell_Ptr())) return 0;
    if (probes&YR_B_PROBE_ZONE) {
        if (f->Fetch_RTTI()==RTTI_AIRCRAFT) q.same_zone=1;
        else if (f->TClass && ZonesReady(f->TClass->MZone)) q.same_zone=f->Is_In_Same_Zone_As(t);
    }
    if ((probes&YR_B_PROBE_ENTRY) && t->Fetch_RTTI()==RTTI_BUILDING) {
        const auto* site=static_cast<BuildingClass*>(t);
        if (!site->Class) return 0;
        q.capacity=site->Class->MaxNumberOccupants;
        q.occupants=site->Occupants.Count();
        if (site->Class->Bunker && f->Fetch_RTTI()==RTTI_UNIT) {
            q.capacity=1;
            q.occupants=site->BunkerLinkedItem!=nullptr;
            q.occupy=f->House==site->House && site->ActuallyPlacedOnMap && !q.disabled &&
                !q.transported && !site->Deactivated && !site->Is_Immobilized() &&
                site->CurrentMission!=MISSION_DECONSTRUCTION && site->CurrentMission!=MISSION_CONSTRUCTION &&
                !q.occupants && !f->BunkerLinkedItem && f->TClass && f->FUN_0070FB50() &&
                (!site->HasAnyLink() || site->ContainsLink(f));
        } else if (f->Fetch_RTTI()==RTTI_INFANTRY) {
            auto* infantry=static_cast<InfantryClass*>(f);
            q.capture=infantry->Class->IsEngineer && !f->House->Is_Ally(site->House) ? EngineerEntry(*site) : 0;
            q.occupy=!site->IsBeingWarpedOut() && site->CanBeOccupiedBy(infantry);
        }
    }
    if (probes&YR_B_PROBE_WEAPON) {
        q.slot=slot<0 ? f->What_Weapon_Should_I_Use(t) : slot;
        q.weapon.struct_size=sizeof(q.weapon);
        q.weapon_valid=ProbeCandidate(f,t,q.slot,(probes&YR_B_PROBE_RANGE)!=0,&q.weapon,true);
        if (q.weapon_valid) {
            const auto* w=f->Get_Class_Weapon_Data(q.slot)->Weapon;
            q.spawner=w->Spawner; q.damage=w->Attack;
        }
    }
    if (out->struct_size>=sizeof(YR_BTacticsDetailV1)) {
        const auto* type=script ? script->Current_Type() : nullptr;
        q.struct_size=sizeof(YR_BTacticsDetailV1);
        const YR_BTacticsDetailV1 full{q,type ? type->Fetch_Heap_ID() : -1,team ? team->CreationFrame : -1};
        if (out->struct_size>=sizeof(YR_BResponderV1)) {
            YR_BResponderV1 row{full,-1,-1,0};
            row.detail.base.struct_size=sizeof(row);
            if (team) {
                row.team_size=team->Total;
                row.first_member=Ref(team->Member);
                row.next_member=Ref(f->Member);
                if (team->Class) {
                    row.team_type=team->Class->Fetch_Heap_ID();
                    if (team->Class->IsSuicide) row.team_flags|=YR_B_TEAM_SUICIDE;
                }
                if (team->IsReforming) row.team_flags|=YR_B_TEAM_REFORM;
                if (team->IsRegrouping) row.team_flags|=YR_B_TEAM_REGROUP;
                if (team->Suspended) row.team_flags|=YR_B_TEAM_SUSPENDED;
                if (team->IsLeaveMap) row.team_flags|=YR_B_TEAM_LEAVING;
                if (team->House!=f->House) row.team_flags|=YR_B_TEAM_FOREIGN;
                if (type && q.line>=0 && q.line<type->MissionCount && q.line<MAX_TEAM_MISSIONS) {
                    const auto& step=type->MissionList[q.line];
                    row.action=int(step.Mission);
                    row.argument=step.Data.Value;
                }
            }
            if ((probes&YR_B_PROBE_ENTRY) && t->Fetch_RTTI()==RTTI_BUILDING) {
                const auto* site=static_cast<BuildingClass*>(t);
                if (site->Class->IsBridgeRepairHut) {
                    row.site_flags|=YR_B_SITE_BRIDGE_HUT;
                    if ((probes&YR_B_PROBE_BRIDGE) && f->Fetch_RTTI()==RTTI_INFANTRY &&
                        static_cast<const InfantryClass*>(f)->Class->IsEngineer &&
                        site->ActuallyPlacedOnMap && !site->IsBeingWarpedOut() &&
                        site->CurrentMission!=MISSION_DECONSTRUCTION && site->CurrentMission!=MISSION_CONSTRUCTION &&
                        Map.Can_Repair_Bridge(site->Center_Coord().As_Cell()))
                        row.site_flags|=YR_B_SITE_CAN_REPAIR;
                }
                if (site->Class->Bunker) row.site_flags|=YR_B_SITE_BUNKER;
                if (site->HasAnyLink()) row.site_flags|=YR_B_SITE_RESERVED;
                if (site->BunkerLinkedItem==f) row.site_flags|=YR_B_SITE_LINKED_ACTOR;
                if (site->ActuallyPlacedOnMap) row.site_flags|=YR_B_SITE_PLACED;
                if (site->IsPowerOnline()) row.site_flags|=YR_B_SITE_POWERED;
                if (site->Deactivated) row.site_flags|=YR_B_SITE_DISABLED;
                if (site->IsUnderEMP()) row.site_flags|=YR_B_SITE_EMP;
                if (site->IsBeingWarpedOut()) row.site_flags|=YR_B_SITE_WARP;
                if (site->CurrentMission==MISSION_DECONSTRUCTION) row.site_flags|=YR_B_SITE_SELLING;
                if (site->IsDiscoveredByComputer) row.site_flags|=YR_B_SITE_DISCOVERED;
            }
            if (out->struct_size>=sizeof(YR_BRouteFactsV1)) {
                const auto pos=f->As_Coord();
                row.detail.base.struct_size=sizeof(YR_BRouteFactsV1);
                const YR_BRouteFactsV1 facts{row,int(f->MegaMissionIsAttackMove()),int(f->In_Air()),
                    f->TClass->Fetch_Heap_ID(),{pos.X,pos.Y,pos.Z}};
                if (out->struct_size>=sizeof(YR_BRoutePressureV1)) {
                    YR_BRoutePressureV1 pressure{facts,f->AttackMoveFollowerPressure};
                    pressure.base.base.detail.base.struct_size=sizeof(pressure);
                    std::memcpy(out,&pressure,sizeof(pressure));
                } else std::memcpy(out,&facts,sizeof(facts));
            } else std::memcpy(out,&row,sizeof(row));
        } else std::memcpy(out,&full,sizeof(full));
    } else *out=q;
    return 1;
}
bool SameOrder(const YR_BTacticsV1& a,const YR_BTacticsV1& b) noexcept {
    return a.tick==b.tick && a.unit_id==b.unit_id && a.current==b.current && a.queued==b.queued &&
        a.started==b.started && a.target_id==b.target_id && a.destination_id==b.destination_id &&
        a.team==b.team && a.script==b.script && a.line==b.line && a.step_done==b.step_done &&
        a.focus_id==b.focus_id && a.mission_target_id==b.mission_target_id;
}
int32_t __cdecl Direct(uint64_t token,uint32_t mode,const YR_TechnoRefV1* actor,
    const YR_BTacticsV1* expected,const YR_TechnoRefV1* target,const YR_TechnoRefV1* previous) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    const bool restore=mode==YR_B_RESTORE_FOCUS, clear=mode==YR_B_STAND_DOWN;
    const bool repair=mode==YR_B_REPAIR_BRIDGE;
    const bool entry=repair || mode==YR_B_CAPTURE || mode==YR_B_OCCUPY;
    if (!actor || !expected || expected->struct_size<sizeof(*expected) ||
        mode<YR_B_REDIRECT || mode>YR_B_REPAIR_BRIDGE || (previous && !restore) ||
        (clear && target) || (!clear && !restore && !target)) return YR_SIM_BAD_ARGUMENT;
    auto* h=House(expected->owner);
    if (!h || h->IsDefeated || expected->tick!=Frame) return YR_SIM_EXPIRED;
    if (h->Is_Human_Player() || h->Is_Player_Control() || !h->IsStarted) return YR_SIM_DENIED;
    YR_BResponderV1 detail{};
    auto& q=detail.detail.base;
    q.struct_size=repair ? sizeof(detail) : sizeof(q);
    const unsigned probes=repair ? YR_B_PROBE_ENTRY|YR_B_PROBE_BRIDGE : entry ? YR_B_PROBE_ENTRY : 0;
    if (!Tactics(actor,target,probes,-1,&q) ||
        h!=House(q.owner) || !SameOrder(*expected,q)) return YR_SIM_EXPIRED;
    if (q.disabled || q.transported || q.controlled) return YR_SIM_REJECTED;
    auto* f=static_cast<FootClass*>(Live(actor));
    auto* t=Live(target);
    auto* prior=Live(previous);
    if (!f || (previous && !CanDirect(prior)) || (target && !CanDirect(t))) return YR_SIM_EXPIRED;
    if (t && !restore) {
        if (expected->opponent_id!=q.opponent_id || House(expected->opponent)!=t->House) return YR_SIM_EXPIRED;
        if (!repair && mode!=YR_B_OCCUPY && h->Is_Ally(t->House)) return YR_SIM_REJECTED;
    }
    ReadOnlyScope guard;
    if (mode==YR_B_REDIRECT || restore) {
        auto* team=f->Team;
        if (!team || q.team<=0 || q.script<=0 || team->House!=h || !team->Script ||
            !team->Script->Current_Type() || team->IsNextMission || team->Suspended ||
            team->IsLeaveMap || prior==f) return YR_SIM_REJECTED;
        auto* mission=restore ? prior : t;
        if (team->Target==t && team->MissionTarget==mission) return YR_SIM_REJECTED;
        // Match the two focus links, without forcibly resetting member orders.
        team->Target=t;
        team->MissionTarget=mission;
        return team->Target==t && team->MissionTarget==mission ? 1 : YR_SIM_REJECTED;
    }
    const bool bunker=mode==YR_B_OCCUPY && f->Fetch_RTTI()==RTTI_UNIT;
    const auto mission=clear ? MISSION_GUARD : bunker ? MISSION_ENTER : entry ? MISSION_CAPTURE : MISSION_ATTACK;
    if (f->Team || !YR::Common::Orders::Accepts(*f,mission) ||
        (repair && !(detail.site_flags&YR_B_SITE_CAN_REPAIR)) ||
        (mode==YR_B_CAPTURE && q.capture<=0) || (mode==YR_B_OCCUPY && q.occupy!=1)) return YR_SIM_REJECTED;
    const auto valid=[&]() {
        return Live(actor)==f && CanDirect(f) && f->House==h && !f->Team &&
            (!t || (Live(target)==t && CanDirect(t) && t->House==House(q.opponent)));
    };
    auto* aim=entry && mode!=YR_B_CAPTURE ? nullptr : t;
    auto* destination=entry ? t : nullptr;
    if (f->TarCom==aim && f->NavCom==destination &&
        (f->MissionQueue==mission || (f->MissionQueue==MISSION_NONE && f->CurrentMission==mission)))
        return YR_SIM_REJECTED;
    if (f->NavCom!=destination) f->Assign_Destination(destination,true);
    if (!valid()) return YR_SIM_EXPIRED;
    // UnitClass::Assign_Destination sends HELLO and DOCKING itself.
    // A failed reservation may leave a movement destination, but is not
    // admission and must not be counted as a successful ENTER order.
    if (f->NavCom!=destination || (bunker && !t->ContainsLink(f))) return YR_SIM_REJECTED;
    if (f->TarCom!=aim) f->Assign_Target(aim);
    if (!valid()) return YR_SIM_EXPIRED;
    if (f->TarCom!=aim) return YR_SIM_REJECTED;
    f->QueueMission(mission,true);
    if (!valid()) return YR_SIM_EXPIRED;
    if (f->TarCom!=aim || f->NavCom!=destination) return YR_SIM_REJECTED;
    return f->MissionQueue==mission ? 2 : f->CurrentMission==mission ? 1 : YR_SIM_REJECTED;
}
}

namespace {
int32_t __cdecl TargetFacts(YR_BHouseV1 viewer,const YR_TechnoRefV1* firer,
    const YR_TechnoRefV1* target,int weapon,int warhead,YR_BTargetFactsV1* out) noexcept {
    auto* h=House(viewer);
    if (!h || !out || out->struct_size<sizeof(*out) || weapon< -1 ||
        (weapon>=0 && (weapon>=Weapons.Count() || !Weapons[weapon])) ||
        unsigned(warhead)>=unsigned(Warheads.Count()) || !Warheads[warhead]) return 0;
    auto* t=Live(target);
    auto* a=Live(firer);
    if (!CanDirect(t) || (firer && !CanDirect(a))) return 0;
    ReadOnlyScope guard;
    const auto* cell=t->Get_Cell_Ptr();
    if (!cell) return 0;
    const auto p=t->Get_Coord();
    YR_BTargetFactsV1 v{sizeof(v),HouseKey(t->House),{p.X,p.Y,p.Z}};
    v.legal=t->TClass->IsLegalTarget;
    v.warping=t->IsBeingWarpedOut(); v.air=t->In_Air();
    v.allied=h->Is_Ally(t->House); v.disguised=t->IsDisguisedAs(h);
    v.cloaked=t->Cloak==CLOAKED;
    v.sensed=unsigned(viewer.slot)<std::size(cell->SensorsOfHouses) && cell->Is_Sensed(HousesType(viewer.slot));
    if (t->Fetch_RTTI()==RTTI_BUILDING) {
        const auto* type=static_cast<const BuildingClass*>(t)->Class;
        v.width=type->Width(); v.height=type->Height(false);
    }
    v.armor=Shield::Armor(*t,Warheads[warhead]);
    v.damage100=EstimateDamage(100,Warheads[warhead],*t,0);
    if (out->struct_size>=sizeof(YR_BTargetDetailsV1)) {
        auto* details=reinterpret_cast<YR_BTargetDetailsV1*>(out);
        details->verses_nonzero=Warheads[warhead]->Versus(ArmorType(v.armor))!=0.;
        details->protection=t->IsIronCurtained() ? (t->ForceShielded ? YR_B_FORCE : YR_B_IRON) : 0;
        v.struct_size=sizeof(*details);
    }
    v.range=weapon>=0 ? Weapons[weapon]->Range : 0;
    v.air_bonus=a ? a->TClass->AirRangeBonus : 0;
    *out=v;
    return 1;
}
}

namespace {
int32_t __cdecl Endpoint(const YR_TechnoRefV1* t,const YR_ObjectRefV1* object,
    int slot,YR_BPointV1* out) noexcept {
    if (!out || !YR::Common::OnSimulationThread() || (!!object==!!t) ||
        slot< -1 || slot>=TechnoTypeClass::MAX_WEAPONS || (object && slot>=0)) return 0;
    ReadOnlyScope guard;
    auto* actor=Live(t);
    const ObjectClass* obj=object ? References::Resolve(*object) : actor;
    if (!obj || !obj->IsActive || obj->IsInLimbo || (t && !CanDirect(actor))) return 0;
    if (slot>=0) {
        if (!actor->Is_Valid_Weapon_Index(slot)) return 0;
        const auto* data=actor->Get_Class_Weapon_Data(slot);
        if (!data || !data->Weapon) return 0;
    }
    const auto c=slot<0 ? obj->Center_Coord() : actor->Fire_Coord(slot,Coord(0,0,0));
    *out={c.X,c.Y,c.Z};
    return 1;
}
}
static unsigned EffectFlags(const TechnoClass& t) noexcept {
    unsigned flags=t.IsIronCurtained() ? (t.ForceShielded ? YR_B_FORCE : YR_B_IRON) : 0;
    if (t.Berzerk) flags|=YR_B_BERSERK;
    if (t.Targeting_Airstrike()) flags|=YR_B_AIRSTRIKE;
    return flags;
}
static YR_BTintV1 EffectColors(unsigned flags) noexcept {
    const auto rgb=[](int index)->int {
        if (unsigned(index)>=std::size(Rule->ColorAdd)) return -1;
        const auto& c=Rule->ColorAdd[index];
        return (int(c.Get_Red())<<16)|(int(c.Get_Green())<<8)|int(c.Get_Blue());
    };
    return {rgb(Rule->IronCurtainColor),rgb(Rule->ForceShieldColor),
        rgb(Rule->BerserkColor),rgb(Rule->LaserTargetColor),flags};
}
unsigned short Tint(const TechnoClass& t,unsigned short fallback) noexcept {
    if (!Rule || !t.TClass || !Enabled(YR_B_TINT)) return fallback;
    const auto flags=EffectFlags(t);
    if (!flags) return fallback;
    auto e=Native(YR_B_TINT,fallback,t.House,&t);
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.data.tint=EffectColors(flags);
    return static_cast<unsigned short>(Reduce(e,0,65535));
}
void RankAnimation(TechnoClass& t,int previous,int rank,bool silent) noexcept {
    if (!Enabled(YR_B_RANK_EFFECT) || !Scen || !t.House || !t.IsActive || t.IsInLimbo) return;
    auto e=Native(YR_B_RANK_EFFECT,-1,t.House,&t);
    if (!e.actor.registration) return;
    e.kind=2-rank;
    e.data.scene.frame=2-previous;
    e.data.scene.flags=silent;
    const auto p=t.Center_Coord();
    e.position={p.X,p.Y,p.Z};
    const auto r=Decide(e);
    const int index=r.count ? r.animations[r.count==1 ? 0 : Scen->RandomNumber(0,int(r.count)-1)] : r.value;
    if (unsigned(index)>=unsigned(AnimTypes.Count())) return;
    auto* type=AnimTypes[index];
    if (!type || (type->End<0 && !type->Get_Image_Data())) return;
    auto* anim=new AnimClass(type,p,0,1);
    if (!anim) return;
    if (anim->IsInLimbo || Live(&e.actor)!=&t) { anim->Release(); return; }
    anim->FUN_00424CA0(t.House);
    anim->Attach_To(&t);
    BindInvoker(*anim,&t);
}
void Colorize(const TechnoClass& t,int kind,bool shrouded,int& brightness,unsigned short& tint) noexcept {
    if (shrouded || !Rule || !t.TClass || !t.House || !t.IsActive || t.IsInLimbo ||
        !Enabled(YR_B_COLORIZE) || !PlayerPtr || !t.IsClearlyVisibleTo(PlayerPtr)) return;
    auto e=Native(YR_B_COLORIZE,tint,t.House,&t);
    if (!e.actor.registration) return;
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.kind=kind;
    YR_BPictureV1 viewer{};
    Viewer(viewer,t.House,&t);
    e.data.color={EffectColors(EffectFlags(t)),brightness,viewer.observer,
        viewer.player_slot,viewer.owner_slot,viewer.allied};
    const auto r=Decide(e);
    tint=static_cast<unsigned short>(r.value);
    int delta=r.dx;
    const unsigned view=viewer.observer || viewer.player_slot<0 || viewer.owner_slot<0 ? 3 :
        viewer.player_slot==viewer.owner_slot ? 0 : viewer.allied ? 1 : 2;
    GameExtensions::PhobosTint(t,view,tint,delta);
    if (GameExtensions::Shield::enabled) GameExtensions::Shield::OverlayTint(t,view,tint,delta);
    if (delta) brightness=int(std::clamp<int64_t>(int64_t(brightness)+delta,0,4000));
}
