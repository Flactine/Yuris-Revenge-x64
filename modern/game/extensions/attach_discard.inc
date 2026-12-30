// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside Obs::PAE immediately before Discard. Definitions are borrowed
// only for the current synchronous query; no provider or object pointers persist.
// DiscardRange must read a non-rebuilding range snapshot (never recurse Stats).
static int DiscardRange(TechnoClass& u);
static const YR_AttachLifecycleRuleV1* DiscardLifecycle(const RuleData& r) noexcept {
    return r.struct_size>=sizeof(YR_AttachLifecycleRuleV1) ?
        reinterpret_cast<const YR_AttachLifecycleRuleV1*>(&r) : nullptr;
}
static uint32_t ExtraWatch(const RuleData& r) noexcept {
    const auto* l=DiscardLifecycle(r);
    // Owner-change is an event, never a polling reason. The existing recipient
    // lease pass polls only when a rule needs dynamic actor-local facts.
    if (!l) return 0;
    const auto flags=l->discard_extra;
    const bool poll=((flags&YR_AE_HARVESTING) && !l->harvesting_stationary) ||
        ((flags&YR_AE_MISSION) && (l->mission_count || (l->ai_missions_set && l->ai_mission_count))) ||
        ((flags&YR_AE_LAND) && l->land_types) || ((flags&YR_AE_SEQUENCE) && l->sequence_count);
    // Both sell and undeploy require a building in deconstruction.
    if (poll) return Inputs::AlwaysPoll;
    uint32_t watch=0;
    if (flags&(YR_AE_IN_RANGE|YR_AE_OUT_OF_RANGE)) watch|=Inputs::TargetRange;
    if (flags&YR_AE_UNDEPLOYING) watch|=YR_AE_SELL;
    return watch;
}
static bool DiscardListHas(const int32_t* values,uint32_t count,int value) noexcept {
    if (!values || count>2048) return false;
    // A rule's bounded enum list cannot be indexed by native object identity.
    // Membership is checked only in the already-required local lease pass;
    // no actor registry traversal, allocation or per-frame cache maintenance.
    for (uint32_t i=0;i<count;++i) if (values[i]==value) return true;
    return false;
}
// Return -1 for historical tails, 0 to continue, 1 to discard, 2 to end the
// entire discard test with false (the source's about-to-harvest interval).
// Run this before other passive tests and omit the old movement block when
// the return is nonnegative. zeroSpeed is a committed pre-rebuild snapshot.
static int ExtraMovementDiscard(TechnoClass& u,const RuleData& r,bool zeroSpeed=false) noexcept {
    const auto* l=DiscardLifecycle(r);
    if (!l) return -1;
    if (!u.Is_Foot()) return 0;
    const auto& foot=static_cast<const FootClass&>(u);
    const bool moving=!zeroSpeed && foot.Locomotion &&
        (l->move_by_destination ? foot.Locomotion->Is_Moving() : foot.Locomotion->Is_Really_Moving_Now());
    if (moving) return (r.discard&YR_AE_MOVING) ? 1 : 0;
    if (l->harvesting_stationary) return (r.discard&YR_AE_STILL) ? 1 : 0;
    bool harvesting=false;
    if (u.Fetch_RTTI()==RTTI_UNIT) harvesting=static_cast<const UnitClass&>(u).IsHarvesting;
    else if (u.Fetch_RTTI()==RTTI_INFANTRY) harvesting=int(static_cast<const InfantryClass&>(u).Doing)==38; // public Shovel sequence
    if (harvesting) return (l->discard_extra&YR_AE_HARVESTING) ? 1 : 0;
    const auto* cell=u.Get_Cell_Ptr();
    if (u.CurrentMission==MISSION_HARVEST && cell && int(cell->Land_Type())==5) return 2;
    return (r.discard&YR_AE_STILL) ? 1 : 0;
}
// Mix distinguishes selling from undeploying by the building's archive target.
// This replaces the old unconditional YR_AE_SELL building branch for new tails.
static bool ExtraSellingDiscard(TechnoClass& u,const RuleData& r) noexcept {
    if (u.Fetch_RTTI()!=RTTI_BUILDING || u.CurrentMission!=MISSION_DECONSTRUCTION) return false;
    const auto* l=DiscardLifecycle(r);
    if (!l) return (r.discard&YR_AE_SELL)!=0;
    return u.ArchiveTarget ? (l->discard_extra&YR_AE_UNDEPLOYING)!=0 : (r.discard&YR_AE_SELL)!=0;
}
static bool ExtraDiscard(TechnoClass& u,Instance& e,const RuleData& r,uint32_t event,bool preview) {
    (void)event;
    const auto* l=DiscardLifecycle(r);
    if (!l || e.channel==Passenger) return false;
    const auto flags=l->discard_extra;
    if ((flags&YR_AE_UNDEPLOYING) && ExtraSellingDiscard(u,r)) return true;
    if ((flags&YR_AE_LAND) && l->land_types) {
        const auto* cell=u.Get_Cell_Ptr();
        if (cell) {
            const unsigned land=unsigned(cell->Land_Type());
            if (land<12 && (l->land_types&(1u<<land))) return true;
        }
    }
    if (flags&YR_AE_MISSION) {
        const bool ai=u.House && !u.House->Is_Human_Player() && l->ai_missions_set;
        if (DiscardListHas(ai ? l->ai_missions : l->missions,
                           ai ? l->ai_mission_count : l->mission_count,int(u.CurrentMission))) return true;
    }
    if ((flags&YR_AE_SEQUENCE) && l->sequence_count) {
        if (u.Fetch_RTTI()==RTTI_INFANTRY) {
            const int sequence=int(static_cast<const InfantryClass&>(u).Doing);
            if (l->sequence_immediate) {
                if (DiscardListHas(l->sequences,l->sequence_count,sequence)) return true;
            } else {
                if (sequence!=e.lastDiscardSequence && DiscardListHas(l->sequences,l->sequence_count,e.lastDiscardSequence)) return true;
                // Preview observes an edge but cannot consume it. A lease
                // refresh/transfer preserves this state, as the original does.
                if (!preview) e.lastDiscardSequence=sequence;
            }
        } else if (!preview) e.lastDiscardSequence=-1;
    }
    if ((flags&(YR_AE_IN_RANGE|YR_AE_OUT_OF_RANGE)) && u.TarCom) {
        int range=-1;
        if (l->has_range_override && std::isfinite(l->range_override_cells) &&
            l->range_override_cells>=double(INT_MIN)/256. && l->range_override_cells<=double(INT_MAX)/256.)
        {
            const double leptons=l->range_override_cells*256.;
            // Leptons INI uses the native nearest-integer conversion. Preserve
            // its positive-range rounding, without the source's negative F2I bug.
            range=int(leptons>=0. ? (std::min)(double(INT_MAX),leptons+.5) : leptons);
        }
        else range=DiscardRange(u);
        const int distance=u.Distance(u.TarCom);
        // Both original comparisons are inclusive. With no selected weapon,
        // range remains -1, so OutOfRange still matches a real target.
        if (((flags&YR_AE_IN_RANGE) && distance<=range) ||
            ((flags&YR_AE_OUT_OF_RANGE) && distance>=range)) return true;
    }
    return false;
}
// Called before House is assigned at both Captured and Set_Owner entry points.
// Pass Units::restoringPassenger==&u to identify an exit restoration precisely.
// Do not call for newly granted next-country effects in this same transition.
static bool DiscardOnOwnerChange(TechnoClass& u,HouseClass* next,const RuleData& r,bool revertOnExit=false) noexcept {
    const auto* l=DiscardLifecycle(r);
    if (!l || !(l->discard_extra&YR_AE_OWNER_CHANGE) || !next || !u.House || next==u.House) return false;
    if ((l->owner_ignore_revert && revertOnExit) || (u.Transporter && !revertOnExit)) return false;
    if (l->owner_human_to_computer && l->owner_computer_to_human) return true;
    const bool human=u.House->Is_Human_Player();
    return human!=next->Is_Human_Player() &&
        (human ? l->owner_human_to_computer!=0 : l->owner_computer_to_human!=0);
}
