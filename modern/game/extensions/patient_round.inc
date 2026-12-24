// SPDX-License-Identifier: GPL-3.0-or-later
// Included after RepairPatrol. Only the optional offline planner batches
// repair work. Member AI still owns the chase/return and withdrawal paths.
const YR_PatientPlansV1* PatientPlanner() {
    auto* api=Policies::Tail<YR_PatientPlansV1>(YR_UNIT_POLICY_SERVICE);
    return api && api->base.semantics==1 && api->prefer && RulesActive() ? api : nullptr;
}
bool RepairWeapon(TechnoClass& t,int slot) {
    const auto* w=t.Get_Class_Weapon_Data(slot);
    return w && w->Weapon && w->Weapon->Attack<0;
}
void RepairRound(TechnoClass& parent,const Plan& plan,const YR_PatientPlansV1& api) {
    const auto& data=plan.data;
    const int id=parent.Fetch_ID();
    const auto* name=parent.TClass->Name();
    if (!B3::Choice(YR_DECIDE_PATROL_DUE,name,id,Frame,(unsigned(Frame)+unsigned(id))%15==0,
            0,1,0,id)) return;
    // One native local query per due hive, replacing one per repairer.
    // Keep up to 64 injured candidates inline. Bigger local encounters
    // spill instead of losing legal targets to a pre-policy shortlist.
    TechnoClass* roster[64];
    uint64_t slots=0;
    TechnoClass* local[64];
    size_t count=0;
    std::vector<TechnoClass*> spill;
    auto collect=[&](TechnoClass& t) {
        if (!t.TClass || t.DestructionSettled) return false;
        if (t.SpawnParent==id && t.House==parent.House && unsigned(t.SpawnSlot)<128) {
            const unsigned i=t.SpawnSlot&SlotMask;
            if (i<data.count && plan.slots[i]==t.TClass && t.Is_Foot() &&
                !t.Is_Immobilized() && !t.IsBeingWarpedOut() && t.MissionQueue==MISSION_NONE &&
                (RepairWeapon(t,0) || RepairWeapon(t,1))) {
                const int d=t.Planar_Distance(&parent);
                if (d<=data.radius*CELL_LEPTON && d<=data.chase*CELL_LEPTON) {
                    roster[i]=&t;
                    slots|=1ull<<i;
                }
            }
        }
        if (t.Strength>=t.TClass->MaxStrength || !parent.House->Is_Ally(t.House) ||
            parent.Planar_Distance(&t)>data.radius*CELL_LEPTON) return false;
        if (count<64) local[count]=&t;
        else spill.push_back(&t);
        ++count;
        return false;
    };
    collect(parent);
    Nearby(parent,parent.Center_Coord().As_Cell(),data.radius+1,collect);
    const auto epoch=GameModule().ServiceRevision();
    PatientRound round;
    // Each slot may use different weapons and ranges. Native eligibility
    // is checked before the pairwise policy, never inside a sort predicate.
    while (slots) {
        auto& member=*roster[PatientRound::PopSlot(slots)];
        const Cell here=member.Center_Coord().As_Cell();
        TechnoClass* best=nullptr;
        YR_PatientV1 choice{};
        bool legacy=false;
        for (size_t i=0;i<count;++i) {
            auto* t=i<64 ? local[i] : spill[i-64];
            if (t==&member || t==best) continue;
            const int which=member.What_Weapon_Should_I_Use(t);
            if (which<0 || !member.Is_Valid_Weapon_Index(which) || !RepairWeapon(member,which)) continue;
            const auto error=member.GetFireErrorWithoutRange(t,which);
            if (error!=FIRE_OK && error!=FIRE_REARM) continue;
            const Cell at=t->Center_Coord().As_Cell();
            auto fact=round.Fact(t->Fetch_ID(),t->Strength,t->TClass->MaxStrength,here.X-at.X,here.Y-at.Y);
            if (best) {
                int result=-1;
                try { result=api.prefer(name,data.flags,&fact,&choice); } catch (...) {}
                if (epoch!=GameModule().ServiceRevision()) return;
                if (unsigned(result)>1) { legacy=true; break; }
                if (!result) continue;
            }
            best=t;
            choice=fact;
        }
        if (legacy) {
            // Only on declined/invalid comparisons can the old planner's
            // separate claim and ranking semantics be required.
            if (RepairPatrol(member,parent,data) && member.TarCom) round.Assign(member.TarCom->Fetch_ID());
        } else if (best) {
            if (member.TarCom!=best) member.Assign_Target(best);
            if (member.TarCom==best) {
                round.Assign(choice.id);
                if (member.CurrentMission!=MISSION_ATTACK) member.QueueMission(MISSION_ATTACK,false);
            }
        } else if (member.CurrentMission==MISSION_GUARD) member.QueueMission(MISSION_GUARD_AREA,false);
    }
}
