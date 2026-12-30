// SPDX-License-Identifier: GPL-3.0-or-later
// Included in yrpp_a_world.cpp. Reuse the same tracker and cell validation.
Ref ById(int id) noexcept {
    if (id<=0) return {};
    auto* node=TargetTracker.Find_Index(id);
    if (!node || !node->Data || !node->Data->Is_Techno()) return {};
    const auto& t=*static_cast<const TechnoClass*>(node->Data);
    return t.Fetch_ID()==id && t.IsActive && t.Strength>0 && !t.DestructionSettled ? TechnoRefs::Make(t) : Ref{};
}
int32_t __cdecl DockRequest(uint64_t token,const YR_DockV1* req,int32_t release) {
    if (!Authorized(token) || !CurrentProvider()) return YR_SIM_DENIED;
    if (!req || req->struct_size<sizeof(*req) || req->slot>255 || unsigned(release)>1 ||
        req->host.id==req->client.id) return YR_SIM_BAD_ARGUMENT;
    auto* h=Actor(&req->host);
    auto* c=Actor(&req->client);
    if (!h || !c || !h->House || !c->House || h->House->Fetch_ID()!=req->host_owner ||
        c->House->Fetch_ID()!=req->client_owner) return YR_SIM_EXPIRED;
    if (!Reservations().Docking({CurrentProvider(),req->host.id,int(req->slot),req->client.id,
        req->host_owner,req->client_owner,req->host.kind,req->client.kind},release!=0)) return YR_SIM_REJECTED;
    claimed=!Reservations().Empty();
    return 1;
}
int32_t __cdecl Holder(const Ref* host,uint32_t slot,Ref* out) {
    if (!Available()) return YR_SIM_DENIED;
    if (!out || slot>255) return YR_SIM_BAD_ARGUMENT;
    if (!Actor(host)) return YR_SIM_EXPIRED;
    const auto id=Reservations().Holder(host->id,int(slot));
    const auto ref=ById(id);
    if (id && !ref.registration) return YR_SIM_EXPIRED;
    *out=ref;
    return 1;
}
int32_t __cdecl Pose(const Ref* ref,YR_PoseV1* out) {
    if (!Available()) return YR_SIM_DENIED;
    if (!out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    auto* t=Actor(ref);
    if (!t || !t->House || !t->Techno_Type_Class()) return YR_SIM_EXPIRED;
    const auto anchor=YR::ECS::SpatialPosition::Read(*t);
    const auto facing=YR::ECS::SpatialFacing::Read(*t);
    const auto& p=anchor.point;
    *out={sizeof(*out),t->House->Fetch_ID(),t->Techno_Type_Class()->Fetch_Heap_ID(),p.X,p.Y,p.Z,
        facing.body,facing.turret,int(anchor.layer.deck)};
    return 1;
}
int32_t __cdecl State(const Ref* carrier,YR_TransportStateV1* out) {
    if (!out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    if (!Available()) return YR_SIM_DENIED;
    const auto* h=Actor(carrier);
    if (!h || !h->House) return YR_SIM_EXPIRED;
    YR_ManifestV1 roster{};
    const auto status=carrier->kind==YR_TECHNO_BUILDING ? Garrison(carrier,-1,&roster) : Manifest(carrier,-1,&roster);
    if (status!=1) return status;
    YR_TransportStateV1 state{sizeof(state),roster.count,roster.capacity,h->House->Fetch_ID()};
    if (carrier->kind==YR_TECHNO_UNIT) {
        auto& u=*static_cast<const UnitClass*>(h);
        state.requested=ById(u.LiftRequest);
        state.lifted=ById(u.LiftedUnit);
        state.reserved=ById(u.BoardingRider);
    }
    *out=state;
    return 1;
}
// A native hold is singly linked. One bounded copy per requested snapshot
// avoids rewalking every predecessor for each successive manifest index.
int32_t __cdecl ReadSeats(const Ref* carrier,YR_SeatInfoV1* rows,uint32_t capacity,uint32_t* count) {
    if (!count || !carrier || (!rows && capacity)) return YR_SIM_BAD_ARGUMENT;
    if (!Available() || N::Detail::localAccess) return YR_SIM_DENIED;
    auto* h=Actor(carrier);
    if (!h || !h->House) return YR_SIM_EXPIRED;
    if (carrier->kind==YR_TECHNO_BUILDING) {
        auto& site=*static_cast<BuildingClass*>(h);
        if (!site.Class || site.Class->Tunnel.ID || !site.IsAbsorbAllowed()) return YR_SIM_REJECTED;
    }
    const uint32_t n=h->Cargo.How_Many();
    *count=n;
    if (!rows) return 1;
    if (capacity<n) return YR_SIM_BAD_ARGUMENT;
    const int lifted=carrier->kind==YR_TECHNO_UNIT ? static_cast<UnitClass*>(h)->LiftedUnit : -1;
    const uint32_t flags=(h->IsUnderEMP() ? YR_SEAT_HOST_EMP : 0u) |
        (h->Deactivated ? YR_SEAT_HOST_DISABLED : 0u);
    auto* p=h->Cargo.Attached_Object();
    for (uint32_t i=0;i<n;++i) {
        if (!p || !p->IsActive || !p->IsInLimbo || !p->House || p->Strength<=0 ||
            p->DestructionSettled || (p->Transporter && p->Transporter!=h)) return YR_SIM_EXPIRED;
        const auto* type=p->Techno_Type_Class();
        const auto member=TechnoRefs::Make(*p);
        if (!type || !member.registration || !std::isfinite(type->Size)) return YR_SIM_EXPIRED;
        rows[i]={member,h->House->Fetch_ID(),p->House->Fetch_ID(),type->Fetch_Heap_ID(),type->Cost,
            type->Size,flags | (h->House->Is_Ally(p) ? YR_SEAT_ALLIED : 0u) |
            (p->Fetch_ID()==lifted ? YR_SEAT_SLING : 0u) |
            (p->ParasiteEatingMe ? YR_SEAT_PARASITE : 0u),0};
        if (p->Next && !p->Next->Is_Foot()) return YR_SIM_EXPIRED;
        p=static_cast<FootClass*>(p->Next);
    }
    return p ? YR_SIM_EXPIRED : 1;
}
bool AdjacentSite(BuildingClass& site,Point p) {
    // At most the eight bordering cells; use native foundation links.
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) {
        auto* adjacent=Tile({p.x+x,p.y+y,0});
        if (adjacent && adjacent->Cell_Building()==&site) return true;
    }
    return false;
}
int32_t Evacuate(BuildingClass& site,InfantryClass& rider,Point p) {
    auto* dest=Tile(p);
    if (!dest || p.layer || !rider.IsInLimbo || !AdjacentSite(site,p) || rider.Transporter ||
        rider.Can_Enter_Cell(dest,FACING_NONE,dest->Height)!=MOVE_OK) return YR_SIM_REJECTED;
    Coord location=dest->Closest_Free_Spot(dest->Center_Coord(),false,false);
    if (location==COORD_NONE) return YR_SIM_REJECTED;
    // No garrison back pointer. Limit membership validation to this site.
    int i=site.Occupants.Count();
    while (i && site.Occupants[i-1]!=&rider) --i;
    if (!i) return YR_SIM_REJECTED;
    const YR::Common::Engine::UnloadScope leaving(&rider);
    if (!rider.Unlimbo(location,DIR_N)) return YR_SIM_REJECTED;
    rider.HiddenTick=TechnoClass::HiddenRole::None;
    // Preserve the next shooter when removing an earlier occupant. Native
    // detachment can already have removed this member during Unlimbo.
    const int seat=i-1;
    if (seat<site.Occupants.Count() && site.Occupants[seat]==&rider) {
        site.Occupants.Delete_Index(seat);
        if (site.FiringOccupantIndex>seat) --site.FiringOccupantIndex;
    }
    if (unsigned(site.FiringOccupantIndex)>=unsigned(site.Occupants.Count()))
        site.FiringOccupantIndex=0;
    GameExtensions::Garrison::Mark(rider,0,0,0);
    rider.ShouldGarrisonStructure=false;
    rider.ShouldEnterOccupiable=false;
    rider.Assign_Target(nullptr);
    rider.QueueMission(MISSION_GUARD,false);
    AresDefence::SyncRaid(site);
    site.UpdateThreatInCell(site.Get_Cell_Ptr());
    return 1;
}
int32_t ReloadSeat(TechnoClass* h,TechnoClass* r,const Ref& carrier,const Ref& member) noexcept {
    // Native Transporter is the reverse link. Only real seats use it
    // together with IsInTransport, excluding the external sling below.
    const auto* type=r->Techno_Type_Class();
    if (!h->Is_Foot() || !r->IsInLimbo || r->Transporter!=h || !r->IsInTransport ||
        (carrier.kind==YR_TECHNO_UNIT && static_cast<UnitClass*>(h)->LiftedUnit==r->Fetch_ID()) ||
        !type || !YR::ECS::Magazine::Automatic(*type) || !YR::ECS::Magazine(*r).Due(*type) ||
        r->Deactivated || r->IsUnderEMP() || r->IsBeingWarpedOut() ||
        r->TemporalTargetingMe || !h->Cargo.Is_Something_Attached()) return YR_SIM_REJECTED;
    const auto before=r->Ammo;
    r->Reload();
    if (Actor(&member,true)!=r || Actor(&carrier)!=h) return YR_SIM_EXPIRED;
    return YR::ECS::Magazine(*r).FinishSeat(before,r->Techno_Type_Class()->MaxAmmo)
        ? 1 : YR_SIM_REJECTED;
}
int32_t __cdecl Transport(uint64_t token,const YR_TransportRequestV1* req) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!req || req->struct_size<sizeof(*req) || !req->action || req->action>YR_CARGO_SETTLE ||
        req->carrier.id==req->member.id) return YR_SIM_BAD_ARGUMENT;
    auto* h=Actor(&req->carrier);
    const bool settle=req->action==YR_CARGO_SETTLE;
    const bool consume=settle || req->action==YR_CARGO_CONSUME || req->action==YR_CARGO_CONSUME_CREDIT;
    if (settle && req->struct_size<sizeof(YR_CargoSettlementV1)) return YR_SIM_BAD_ARGUMENT;
    const bool inside=consume || req->action==YR_CARGO_RELOAD || req->action==YR_CARGO_UNLOAD || req->action==YR_CARGO_DROP || req->action==YR_CARGO_EVACUATE || req->action==YR_CARGO_RELEASE;
    auto* r=Actor(&req->member,inside);
    if (!h || !r || !r->House || !h->House || r->House->Fetch_ID()!=req->member_owner ||
        h->House->Fetch_ID()!=req->carrier_owner) return YR_SIM_EXPIRED;
    if (!r->Is_Foot()) return YR_SIM_REJECTED;
    if (req->action==YR_CARGO_BOARD) return Board(token,&req->carrier,&req->member);
    if (req->action==YR_CARGO_UNLOAD) return Unload(token,&req->carrier,&req->member,req->cell);
    if (req->action==YR_CARGO_CANCEL) return ReleaseBoarding(token,&req->carrier,&req->member);
    ReadOnlyScope guard;
    if (consume) {
        const auto* details=settle ? reinterpret_cast<const YR_CargoSettlementV1*>(req) : nullptr;
        if (details && (!std::isfinite(details->factor) || details->factor<0 ||
            details->suppression_ticks<0 || details->credit_kill>1)) return YR_SIM_BAD_ARGUMENT;
        return h->Cargo.ConsumeSeat(*h,*static_cast<FootClass*>(r),
            details ? details->credit_kill!=0 : req->action==YR_CARGO_CONSUME_CREDIT,
            details ? details->factor : 0., details ? details->suppression_ticks : 0,
            settle && req->struct_size>=sizeof(YR_CargoReceiptV1) ? reinterpret_cast<const YR_CargoReceiptV1*>(req)->refund : nullptr) ? 1 : YR_SIM_REJECTED;
    }
    if (req->action==YR_CARGO_RELOAD) return ReloadSeat(h,r,req->carrier,req->member);
    if (req->carrier.kind==YR_TECHNO_BUILDING) {
        if (req->member.kind!=YR_TECHNO_INFANTRY) return YR_SIM_BAD_ARGUMENT;
        auto& site=*static_cast<BuildingClass*>(h);
        auto& inf=*static_cast<InfantryClass*>(r);
        if (req->action==YR_CARGO_EVACUATE) return Evacuate(site,inf,req->cell);
        if (req->action!=YR_CARGO_GARRISON || !inf.Class->Occupier || inf.Transporter || inf.In_Air() ||
            inf.IsOnBridge || !site.CanBeOccupiedBy(&inf) ||
            !AdjacentSite(site,{inf.PositionCell.X,inf.PositionCell.Y,0})) return YR_SIM_REJECTED;
        const int before=site.Occupants.Count();
        // Reserve before native Limbo so an exhausted vector cannot strand
        // a live soldier outside the map without a garrison slot.
        if (before==site.Occupants.Length()) {
            try {
                if (before>=site.Class->MaxNumberOccupants ||
                    !site.Occupants.Resize(before+(std::min)(8,site.Class->MaxNumberOccupants-before)))
                    return YR_SIM_REJECTED;
            } catch (const std::bad_alloc&) { return YR_SIM_REJECTED; }
        }
        inf.FUN_00522910(&site);
        return site.Occupants.Count()>before && site.Occupants[before]==&inf ? 1 : YR_SIM_REJECTED;
    }
    auto* unit=req->carrier.kind==YR_TECHNO_UNIT ? static_cast<UnitClass*>(h) : nullptr;
    if (req->action==YR_CARGO_RELEASE) {
        auto* dest=Tile(req->cell);
        if (!dest || !h->Is_Foot() || r->Transporter!=h || !Nearby(*h,req->cell.x,req->cell.y) ||
            (req->cell.layer && !dest->IsBridgeTraversable) || (unit && unit->LiftedUnit==r->Fetch_ID()))
            return YR_SIM_REJECTED;
        return h->Cargo.TryUnload(*static_cast<FootClass*>(h),*static_cast<FootClass*>(r),*dest,req->cell.layer!=0)
            ? 1 : YR_SIM_REJECTED;
    }
    if (req->action==YR_CARGO_ENTER || req->action==YR_CARGO_ABORT_ENTER) {
        if (!h->Is_Foot() || (req->member.kind!=YR_TECHNO_UNIT && req->member.kind!=YR_TECHNO_INFANTRY) ||
            r->Transporter || r->IsInTransport || !N::Orders::CanOrder(*r)) return YR_SIM_REJECTED;
        auto& foot=*static_cast<FootClass*>(r);
        const bool entering=foot.MissionQueue==MISSION_ENTER ||
            (foot.CurrentMission==MISSION_ENTER && foot.MissionQueue==MISSION_NONE);
        if (req->action==YR_CARGO_ABORT_ENTER) {
            if (!entering || foot.NavCom!=h || !N::Orders::Accepts(foot,MISSION_GUARD)) return YR_SIM_REJECTED;
            foot.QueueMission(MISSION_GUARD,false);
            if (Actor(&req->member)!=r || Actor(&req->carrier)!=h) return YR_SIM_EXPIRED;
            if (foot.MissionQueue!=MISSION_GUARD && foot.CurrentMission!=MISSION_GUARD) return YR_SIM_REJECTED;
            foot.Assign_Destination(nullptr,true);
            if (Actor(&req->member)!=r || Actor(&req->carrier)!=h) return YR_SIM_EXPIRED;
            if (foot.ArchiveTarget==h) foot.ArchiveTarget=nullptr;
            if (unit && unit->BoardingRider==req->member.id) unit->BoardingRider=-1;
            return YR_SIM_QUEUED;
        }
        if (entering || !N::Orders::Accepts(foot,MISSION_ENTER) || (unit && unit->IsDeactivated()) ||
            !h->House->Is_Ally(r) || !r->House->Is_Ally(h) || r->IsTethered ||
            (unit && (unit->LiftRequest>=0 || (unit->BoardingRider>=0 && unit->BoardingRider!=req->member.id))))
            return YR_SIM_REJECTED;
        if (const auto status=CheckBoardingRadio(&req->carrier,&req->member,h,r); status!=1) return status;
        foot.QueueMission(MISSION_ENTER,false);
        if (Actor(&req->member)!=r || Actor(&req->carrier)!=h) return YR_SIM_EXPIRED;
        if (foot.MissionQueue!=MISSION_ENTER && foot.CurrentMission!=MISSION_ENTER) return YR_SIM_REJECTED;
        foot.Assign_Target(nullptr);
        if (Actor(&req->member)!=r || Actor(&req->carrier)!=h) return YR_SIM_EXPIRED;
        foot.Assign_Destination(h,true);
        if (Actor(&req->carrier)!=h || Actor(&req->member)!=r) return YR_SIM_EXPIRED;
        if (foot.NavCom!=h && foot.Transporter!=h) return YR_SIM_REJECTED;
        if (unit && unit->Class->BalloonHover && Nearby(*h,r->PositionCell.X,r->PositionCell.Y) &&
            foot.NavCom==h) unit->BoardingRider=req->member.id;
        return YR_SIM_QUEUED;
    }
    if (!unit) return YR_SIM_BAD_ARGUMENT;
    switch (req->action) {
    case YR_CARGO_RESERVE:
        if (unit->BoardingRider>=0 || unit->LiftRequest>=0 || unit->IsDeactivated() ||
            (req->member.kind!=YR_TECHNO_UNIT && req->member.kind!=YR_TECHNO_INFANTRY) ||
            r->Transporter || r->IsInTransport || !h->House->Is_Ally(r) || !r->House->Is_Ally(h) ||
            !Nearby(*h,r->PositionCell.X,r->PositionCell.Y)) return YR_SIM_REJECTED;
        if (const auto status=CheckBoardingRadio(&req->carrier,&req->member,h,r); status!=1) return status;
        unit->BoardingRider=req->member.id;
        return 1;
    case YR_CARGO_LIFT:
        if ((req->member.kind!=YR_TECHNO_UNIT && req->member.kind!=YR_TECHNO_AIRCRAFT) || !unit ||
            !unit->Locomotion || unit->BoardingRider>=0 || unit->LiftRequest>=0 ||
            !static_cast<FootClass*>(r)->Locomotion ||
            (req->member.kind==YR_TECHNO_UNIT ?
                !unit->Can_Lift_Unit(*static_cast<UnitClass*>(r)) :
                !unit->Can_Lift_Unit(*static_cast<AircraftClass*>(r))) ||
            !N::Orders::CanOrder(*unit) || !N::Orders::Accepts(*unit,MISSION_MOVE)) return YR_SIM_REJECTED;
        unit->QueueMission(MISSION_MOVE,false);
        if (Actor(&req->carrier)!=h || Actor(&req->member)!=r) return YR_SIM_EXPIRED;
        if (unit->MissionQueue!=MISSION_MOVE && unit->CurrentMission!=MISSION_MOVE) return YR_SIM_REJECTED;
        unit->Assign_Destination(r,true);
        if (Actor(&req->carrier)!=h) return YR_SIM_EXPIRED;
        return unit->LiftRequest==req->member.id ? YR_SIM_QUEUED : YR_SIM_REJECTED;
    case YR_CARGO_CANCEL_LIFT:
        if (unit->LiftRequest!=req->member.id) return YR_SIM_REJECTED;
        unit->LiftRequest=-1;
        return 1;
    case YR_CARGO_DROP:
        if (unit->LiftedUnit!=req->member.id || r->Transporter!=h || h->HeightAGL>16 ||
            !unit->Get_Cell_Ptr() || unit->Get_Cell_Ptr()!=Tile(req->cell) || req->cell.layer)
            return YR_SIM_REJECTED;
        return unit->Drop_Lift() ? 1 : YR_SIM_REJECTED;
    default: return YR_SIM_BAD_ARGUMENT;
    }
}
int32_t __cdecl PlanDeploy(uint64_t token,const Ref* ref,int owner,int type,Point dest,uint32_t duration) {
    if (!Authorized(token) || !CurrentProvider()) return YR_SIM_DENIED;
    if (!ref || (ref->kind!=YR_TECHNO_UNIT && ref->kind!=YR_TECHNO_INFANTRY) ||
        duration>INT_MAX/2 || dest.layer) return YR_SIM_BAD_ARGUMENT;
    auto* actor=Actor(ref);
    if (!actor || !actor->House || actor->House->Fetch_ID()!=owner ||
        actor->Techno_Type_Class()->Fetch_Heap_ID()!=type) return YR_SIM_EXPIRED;
    auto* tile=duration ? Tile(dest) : nullptr;
    if (duration && (!tile || !N::Orders::CanOrder(*actor) ||
        (static_cast<FootClass*>(actor)->NavCom && static_cast<FootClass*>(actor)->NavCom!=tile)))
        return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    auto plan=[&](auto& foot) -> int32_t {
        if (!duration) {
            if (!foot.AutoDeployCell || foot.AutoDeployOwner!=owner) return YR_SIM_REJECTED;
            foot.AutoDeployCell=0;
            return 1;
        }
        if (foot.AutoDeployCell || !Units::CanPlanDeployment(foot)) return YR_SIM_REJECTED;
        foot.Plan_Deploy(tile->CellID,duration);
        return foot.AutoDeployCell==dest.y*MAP_CELL_W+dest.x+1 && foot.AutoDeployOwner==owner
            ? YR_SIM_QUEUED : YR_SIM_REJECTED;
    };
    if (ref->kind==YR_TECHNO_INFANTRY) return plan(*static_cast<InfantryClass*>(actor));
    auto& unit=*static_cast<UnitClass*>(actor);
    if (unit.DeploySiteOnly) return YR_SIM_REJECTED;
    return plan(unit);
}
int32_t __cdecl CheckedConversion(uint64_t token,const Ref* ref,int owner,int previous,
        YR_WorldTypeV1 target,Ref* out) {
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!ref || !out || previous<0 || owner<=0) return YR_SIM_BAD_ARGUMENT;
    auto* t=Actor(ref);
    if (!t || !t->House || t->House->Fetch_ID()!=owner || !t->Techno_Type_Class() ||
        t->Techno_Type_Class()->Fetch_Heap_ID()!=previous) return YR_SIM_EXPIRED;
    return Convert(token,ref,target,out);
}
}
// An order owns a real native factory, never the primary or a catalog lane.
// Allocation occurs only on begin. Native FactoryClass::AI is the sole clock.
int32_t __cdecl BuildOrder(uint64_t token,const YR_BuildOrderV1* req,YR_BuildResultV1* out) noexcept try {
    if (!Authorized(token) || !CurrentProvider()) return YR_SIM_DENIED;
    if (!req || req->struct_size<sizeof(*req) || !out || out->struct_size<sizeof(*out) ||
        req->action>YR_BUILD_PLACE || req->expected_id<0 ||
        unsigned(req->building)>=unsigned(BuildingTypes.Count()) ||
        unsigned(req->owner.slot)>=unsigned(Houses.Count())) return YR_SIM_BAD_ARGUMENT;
    const auto r=*req;
    auto* h=Houses[r.owner.slot];
    auto* site=BuildingTypes[r.building];
    if (!N::Scenario().Accepts(r.owner.generation) || !h || h->Fetch_ID()!=r.owner.id ||
        h->IsDefeated || !site) return YR_SIM_EXPIRED;
    if (!h->IsStarted || h->Is_Human_Player() || h->Is_Player_Control()) return YR_SIM_DENIED;
    if (site->BuildCat!=5 || site->Naval || site->IsWall || site->IsFirestormWall ||
        (site->ToOverlay && site->ToOverlay->IsWall) || site->PowersUpBuilding[0] ||
        Units::Universal(site->Name())) return YR_SIM_REJECTED;
    auto* f=ProductionIndex::Independent(*h);
    const auto provider=CurrentProvider();
    if (f && (f->ModuleProvider!=provider || f->Get_House()!=h || f==h->Primary_ForDefenses ||
        f==h->Fetch_Factory(RTTI_BUILDINGTYPE,false,0))) return YR_SIM_DENIED;
    ReadOnlyScope guard;
    YR_BuildResultV1 result{sizeof(result),YR_BUILD_EMPTY,-1,0};
    if (f && !f->Get_Object()) {
        ProductionIndex::CancelIndependent(*h);
        f=nullptr;
    }
    if (r.action==YR_BUILD_BEGIN) {
        if (r.expected_id || f || h->Check_Build_Options(site,false,false,true)<=0) return YR_SIM_REJECTED;
        auto* yard=site->Who_Can_Build_Me(true,false,false,h);
        if (!yard || yard->House!=h || !yard->IsActive || yard->IsInLimbo || yard->Strength<=0)
            return YR_SIM_REJECTED;
        auto candidate=std::make_unique<FactoryClass>();
        candidate->ModuleProvider=provider;
        if (!candidate->Set(*site,*h,false)) return YR_SIM_REJECTED;
        auto* product=candidate->Get_Object();
        if (!product || Core::Fabricating(*candidate) || candidate->Get_House()!=h || !product->IsActive || product->Strength<=0 ||
            ProductionIndex::ProductFactory(*product)!=candidate.get() || !product->IsInLimbo || product->House!=h || product->TClass!=site ||
            product->Fetch_ID()<=0 || !ProductionIndex::BindIndependent(*candidate)) {
            candidate->Abandon();
            return YR_SIM_REJECTED;
        }
        f=candidate.release();
        f->Start(false); // Insufficient funds still arm the native clock.
    } else if (!f) {
        if (r.action!=YR_BUILD_QUERY || r.expected_id) return YR_SIM_EXPIRED;
        *out=result;
        return 1;
    }
    auto* product=f->Get_Object();
    if (!product || product->House!=h || product->TClass!=site || !product->IsInLimbo ||
        !product->IsActive || product->Strength<=0 || ProductionIndex::ProductFactory(*product)!=f ||
        (r.action!=YR_BUILD_BEGIN && (r.expected_id || r.action!=YR_BUILD_QUERY) &&
         product->Fetch_ID()!=r.expected_id)) return YR_SIM_EXPIRED;
    const int id=product->Fetch_ID();
    if (r.action==YR_BUILD_CANCEL) {
        ProductionIndex::CancelIndependent(*h);
        *out=result;
        return 1;
    }
    if (r.action==YR_BUILD_PAUSE) {
        if (f->Has_Completed() || !f->Suspend(true)) return YR_SIM_REJECTED;
    } else if (r.action==YR_BUILD_RESUME) {
        if (f->Has_Completed() || !f->Is_Suspended()) return YR_SIM_REJECTED;
        f->Start(false);
        if (f->Is_Suspended()) return YR_SIM_REJECTED;
    } else if (r.action==YR_BUILD_PLACE) {
        const auto* cell=Tile(r.cell);
        if (!f->Has_Completed() || !cell || r.cell.layer || !LegalSite(site,h,r.cell,cell) ||
            !h->FUN_0050B760(site,cell->CellID)) return YR_SIM_REJECTED;
        auto* builder=product->Who_Can_Build_Me(false,false);
        if (!builder || builder->House!=h || !builder->IsActive || builder->IsInLimbo ||
            builder->Strength<=0) return YR_SIM_REJECTED;
        const auto ref=TechnoRefs::Make(*product);
        if (!ref.registration) return YR_SIM_EXPIRED;
        const int progress=f->Completion();
        if (!product->Unlimbo(Coord(cell->CellID),DIR_N)) return YR_SIM_REJECTED;
        if (ProductionIndex::Independent(*h)!=f || f->Get_Object()!=product ||
            Actor(&ref)!=product || product->House!=h || !f->Completed()) return YR_SIM_EXPIRED;
        delete f;
        *out={sizeof(result),YR_BUILD_PLACED,id,progress};
        return 1;
    }
    result.state=f->Has_Completed() ? YR_BUILD_READY : f->Is_Suspended() ? YR_BUILD_PAUSED : YR_BUILD_ACTIVE;
    result.product_id=id;
    result.progress=f->Completion();
    *out=result;
    return 1;
} catch (...) { return YR_SIM_REJECTED; }
const YR_ActionsV1* Actions() noexcept {
    static constexpr YR_ProjectileActionsV1 table{{{{{sizeof(table),RegisterParameters,Transport,State,References::CopyType,PlanDeploy,RegisterRates,RegisterAfter,Place,CheckedConversion,BuildOrder,RegisterWarp,RegisterCrew,References::Catalog,BindPorts,BindDisguises,BindSpawnSlots,BindLossRules,BindTransitions,BindInitialHealth,BindHitRule,BindOmniAim,BindFastBoard,BindQuickUnload,BindSlaveRelease,BindSurvivors,BindBoardingHeal,BindReserveDock,BindMovement,BindInitialFacing,BindCabin,BindJetTilt,BindCrush,BindCloak,ReadSeats,BindParasite,RegisterScatterParent,RegisterAnimationPlacement},WatchCargo},WatchRetirement},BindQuickQuote},BindTrajectory,ShotMetrics};
    return &table.base.base.base.base;
}
bool ApplyTransitions(TechnoClass& actor,const HouseClass* previous) noexcept {
    if (!N::OnSimulationThread() || !transitionsActive || !actor.IsActive ||
        actor.IsInLimbo || actor.Strength<=0 || actor.DestructionSettled) return false;
    const auto* type=actor.Techno_Type_Class();
    const auto* plan=type ? TransitionFor(*type) : nullptr;
    return plan && TypeUpdates::ApplyBoundTransitions(actor,previous,type,plan)!=TypeUpdates::Result::Unchanged;
}

TypeUpdates::Result TypeUpdates::ApplyBoundTransitions(TechnoClass& actor,const HouseClass* previous,
    const TechnoTypeClass* type,const TransitionBinding* plan) noexcept {
    if (N::Detail::localAccess || ReadOnlyScope::Active() ||
        !actor.House || actor.Transporter || actor.IsInTransport ||
        actor.IsBeingWarpedOut() || actor.IsWarpingIn() || previous==actor.House ||
        (previous && !actor.Is_Foot())) return Result::Unchanged;
    const uint32_t reasons=previous ? YR_TRANSITION_CAPTURE : (YR_TRANSITION_AMMO|YR_TRANSITION_HEALTH);
    if (!plan || !(plan->mask & reasons) ||
        N::Scenario().phase!=N::Phase::Running || !Active()) return Result::Unchanged;
    const Ref ref=TechnoRefs::Make(actor);
    if (!ref.registration) return Result::Unchanged;
    ReadOnlyScope guard;
    auto apply=[&](uint32_t reason) {
        if (!plan || !(plan->mask&reason)) return false;
        const YR_TransitionInputV1 input{sizeof(input),reason,ref,type->Fetch_Heap_ID(),
            actor.House->Fetch_ID(),previous ? previous->Fetch_ID() : -1,actor.Ammo,type->MaxAmmo,
            actor.Strength,type->MaxStrength,uint32_t(actor.House->Is_Human_Player()),
            uint32_t(previous && previous->Is_Human_Player())};
        const int id=plan->query(plan->user,&input);
        if (id<0 || id==input.type) return false;
        auto* to=Type({ref.generation,ref.kind,id});
        return to && Actor(&ref)==&actor && actor.Techno_Type_Class()==type &&
            actor.House && actor.House->Fetch_ID()==input.owner && Convert_Actor_Type(actor,*to);
    };
    if (previous) return apply(YR_TRANSITION_CAPTURE) ? Result::Converted : Result::Unchanged;
    const bool healthFirst=Battle::UnitRule(YR_B_RULE_HEALTH_FIRST,actor,nullptr,0,0,1,
                                            actor.Ammo,actor.Strength)!=0;
    const bool changed=healthFirst ? apply(YR_TRANSITION_HEALTH) :
                                    type->MaxAmmo>0 && apply(YR_TRANSITION_AMMO);
    if (changed) {
        if (Actor(&ref)!=&actor) return Result::Retired;
        type=actor.Techno_Type_Class();
        plan=type ? TransitionFor(*type) : nullptr;
    }
    const bool second=healthFirst ? (type && type->MaxAmmo>0 && apply(YR_TRANSITION_AMMO)) :
                                   apply(YR_TRANSITION_HEALTH);
    if (second && cargoWatchActive && Actor(&ref)!=&actor) return Result::Retired;
    return changed || second ? Result::Converted : Result::Unchanged;
}

void SeatedReload(InfantryClass& rider) noexcept {
    const auto* type=rider.Techno_Type_Class();
    if (!type || !YR::ECS::Magazine::Automatic(*type) || !YR::ECS::Magazine(rider).Due(*type)) return;
    bool applied=false;
    if (!Parameter(rider,YR_PARAM_SEATED_RELOAD,0,0,1,&applied) || !applied) return;
    auto* host=rider.Transporter;
    if (!host || !host->House || !rider.House) return;
    const auto carrier=TechnoRefs::Make(*host), member=TechnoRefs::Make(rider);
    if (Actor(&carrier)!=host || Actor(&member,true)!=&rider) return;
    ReadOnlyScope guard;
    ReloadSeat(host,&rider,carrier,member);
}
bool InfantryTransition(InfantryClass& infantry,uint32_t parameter) noexcept {
    if (!Available() || N::Detail::localAccess || ReadOnlyScope::Active() ||
        infantry.IsInLimbo || !infantry.IsActive || infantry.Strength<=0 || infantry.DestructionSettled) return false;
    const int index=Parameter(infantry,parameter,-1,-1,InfantryTypes.Count()-1);
    if (index<0 || !InfantryTypes[index] || infantry.Class==InfantryTypes[index]) return false;
    ReadOnlyScope guard;
    return Convert_Actor_Type(infantry,*InfantryTypes[index]);
}
