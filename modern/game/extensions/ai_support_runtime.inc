// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside AIField. Snapshots are native, swizzled and CRC-covered.
namespace {
void EndTeamSupport(TeamClass& team,bool restore) {
    if (!team.AISupport.active) return;
    const auto saved=team.AISupport;const auto combat=team.AISupportCombat;
    auto* threat=team.AISupportThreat;
    team.AISupport.active=0;team.AISupportCombat={};
    if (indexed) {const auto i=supporting.find(saved.owner);if(i!=supporting.end() && !--i->second) supporting.erase(i);}
    const bool same=restore && team.House && team.House->Fetch_ID()==saved.owner && team.Script &&
        team.Script->Fetch_ID()==saved.script && team.Script->Current_Line()==saved.line;
    // Only the interrupted team's bounded membership chain is visited on release.
    // Native member refs preserve prior orders even when their targets disappear.
    if (GameActive) TeamCombatOrders::Stop(team,threat);
    for (auto* f=team.Get_Member();f;f=f->Member) RestoreSupport(*f,team.Fetch_ID(),same);
    if (!same) {team.AISupport={};team.AISupportTarget=nullptr;team.AISupportMission=nullptr;team.AISupportThreat=nullptr;return;}
    team.Assign_Mission_Target(team.AISupportMission);team.Target=team.AISupportTarget;
    team.AISupport={};team.AISupportTarget=nullptr;team.AISupportMission=nullptr;team.AISupportThreat=nullptr;
    team.Combat=combat;
    team.IsNextMission=saved.next!=0;team.TargetNotAssigned=saved.not_assigned!=0;team.IsMoving=saved.moving!=0;
    team.TimeOut=saved.timeout;
    const unsigned elapsed=unsigned(Frame)-unsigned(saved.started);
    if (team.Flow.period) team.Flow.started+=elapsed;
    if (team.Combat.waiting) team.Combat.retryStart+=elapsed;
    team.ReviewFrame+=int(elapsed);team.ReviewChanged+=int(elapsed);
}
bool ReviewTeamSupport(TeamClass& team) {
    auto& s=team.AISupport;
    if (!config.support || !Active(team.House) || !team.Class || !team.Script || team.Suspended || team.IsReforming ||
        team.IsLeaveMap || team.House->Fetch_ID()!=s.owner || team.Script->Fetch_ID()!=s.script ||
        team.Script->Current_Line()!=s.line) {EndTeamSupport(team,false);return false;}
    auto* leader=TeamCombatOrders::Leader(team,true);
    if (!leader) {EndTeamSupport(team,true);return false;}
    // A changed membership or command invalidates the whole shared diversion.
    for (auto* f=team.Get_Member();f;f=f->Member) if (f->AISupport.team!=team.Fetch_ID() ||
        !Live(f) || f->House!=team.House || f->MindControlledBy || f->IsInLimbo || f->IsInTransport ||
        f->Transporter || f->Absorbed || f->Deactivated || f->IsUnderEMP() || f->OperatorDeactivated || f->PowerDeactivated ||
        (!s.returning && f->TarCom && f->TarCom!=team.AISupportThreat)) {EndTeamSupport(team,true);return false;}
    const auto point=leader->Get_Coord();
    if (s.returning) {
        const Cell home=Coord(s.home_x,s.home_y,0).As_Cell();
        if (!Map.Is_Valid(home)) {EndTeamSupport(team,true);return false;}
        bool arrived=true;
        for (auto* f=team.Get_Member();f;f=f->Member) {
            const auto p=f->Get_Coord();const int64_t dx=int64_t(p.X)-s.home_x,dy=int64_t(p.Y)-s.home_y;
            if (dx*dx+dy*dy>int64_t(3*CELL_LEPTON_W)*(3*CELL_LEPTON_W)) arrived=false;
            if (f->NavCom && f->NavCom!=&Map[home]) {EndTeamSupport(team,false);return false;}
        }
        if (arrived || unsigned(Frame)-unsigned(s.return_started)>=600) {EndTeamSupport(team,true);return false;}
        return true;
    }
    auto* threat=team.AISupportThreat;
    const bool live=Live(threat) && !threat->IsInLimbo && !team.House->Is_Ally(threat->House);
    const auto target=live ? threat->Get_Coord():point;
    const int slot=live ? leader->What_Weapon_Should_I_Use(threat):-1;
    const auto* data=slot>=0 ? leader->Get_Class_Weapon_Data(slot):nullptr;
    const bool range=data && data->Weapon && leader->Distance(threat)<=data->Weapon->Range;
    const PH_SupportOrderV1 order{s.protect_x,s.protect_y,s.home_x,s.home_y,point.X,point.Y,target.X,target.Y,
        Frame,s.started,1,int(team.MissionTarget==threat),int(live),int(range),int(leader->TClass->Naval),int(leader->In_Air())};
    const int action=Service()->support_review(&config,&order,team.House->AIAttacker==threat &&
        unsigned(Frame)-unsigned(team.House->AIJobs.incident_frame)<=unsigned(config.quiet));
    if (!action) {TeamCombatOrders::Attack(team,*threat);return true;}
    if (action!=3 || leader->In_Air()) {EndTeamSupport(team,action!=1);return false;}
    const Cell home=Coord(s.home_x,s.home_y,0).As_Cell();
    if (!Map.Is_Valid(home)) {EndTeamSupport(team,true);return false;}
    TeamCombatOrders::Stop(team,threat);s.returning=1;s.return_started=Frame;
    for (auto* f=team.Get_Member();f;f=f->Member) if (f->Fetch_RTTI()!=RTTI_AIRCRAFT) {
        f->Assign_Target(nullptr);f->Assign_Destination(&Map[home]);f->QueueMission(MISSION_MOVE,true);
    }
    return true;
}
bool OfferTeamSupport(TeamClass& team,FootClass& leader) {
    if (!config.support || team.Raid.phase || team.Flow.calls || !team.IsMoving || team.IsNextMission ||
        team.TargetNotAssigned || team.IsUnderStrength || team.AISupport.active) return false;
    auto& h=*team.House;auto* attacker=h.AIAttacker;auto* victim=h.AIVictim;
    if (!Live(attacker) || !victim || h.Is_Ally(attacker->House) || attacker->IsInLimbo ||
        unsigned(Frame)-unsigned(h.AIJobs.incident_frame)>unsigned(config.quiet)) return false;
    // Actual members must all qualify; no proxy or leader-only eligibility.
    for (auto* f=team.Get_Member();f;f=f->Member) {
        const auto* type=f->Techno_Type_Class();
        if (!Live(f) || !type || f->House!=&h || f->AIJob.id || f->AISupport.team || f->IsInLimbo || f->Transporter ||
            f->IsInTransport || f->Absorbed || f->Deactivated || f->IsUnderEMP() || f->OperatorDeactivated ||
            f->PowerDeactivated || f->MindControlledBy || type->ResourceGatherer || type->DeploysInto ||
            f->Cargo.How_Many() || !TeamCombatOrders::CanAttack(*f,*attacker) ||
            ((f->Fetch_RTTI()==RTTI_AIRCRAFT || type->ConsideredAircraft) && type->MaxAmmo>0 && f->Ammo<=0) ||
            (f->Fetch_RTTI()==RTTI_INFANTRY && static_cast<InfantryClass*>(f)->Class->IsEngineer)) return false;
    }
    const auto p=leader.Get_Coord(),target=attacker->Get_Coord();const auto protect=Coord(h.AIJobs.protect_x,h.AIJobs.protect_y,0);
    const int radius=(leader.TClass->Naval ? config.naval_radius:config.radius)*CELL_LEPTON_W;
    const int64_t dx=int64_t(p.X)-protect.X,dy=int64_t(p.Y)-protect.Y;
    if (dx*dx+dy*dy>int64_t(radius)*radius) return false;
    const bool visible=attacker->IsDiscoveredByComputer && (attacker->Cloak!=CLOAKED || Map[attacker->Get_Cell()].Is_Sensed(h.HeapID));
    const PH_SupportIncidentV1 incident{protect.X,protect.Y,target.X,target.Y,Frame,h.AIJobs.incident_frame,
        1,1,int(visible),int(Live(victim)),int(victim->House==&h),int(leader.TClass->Naval),int(visible),int(victim->In_Air()!=attacker->In_Air())};
    const int slot=leader.What_Weapon_Should_I_Use(attacker);const auto* data=slot>=0 ? leader.Get_Class_Weapon_Data(slot):nullptr;
    const auto count=supporting.find(h.Fetch_ID());
    if (Service()->support_offer(&config,&incident,count==supporting.end()?0:count->second,1,
        data && data->Weapon && leader.Distance(attacker)<=data->Weapon->Range)!=1) return false;
    team.AISupport={1,h.Fetch_ID(),Frame,p.X,p.Y,protect.X,protect.Y,team.Script->Fetch_ID(),team.Script->Current_Line(),
        (std::max)(0,int(team.TimeOut)),int(team.IsNextMission),int(team.TargetNotAssigned),int(team.IsMoving),0,0};
    team.AISupportTarget=team.Target;team.AISupportMission=team.MissionTarget;team.AISupportThreat=attacker;
    team.AISupportCombat=team.Combat;TeamCombat::Reset(team.Combat);
    for (auto* f=team.Get_Member();f;f=f->Member) SnapshotSupport(*f,team.Fetch_ID());
    ++supporting[h.Fetch_ID()];team.Assign_Mission_Target(attacker);TeamCombatOrders::Attack(team,*attacker);return true;
}
}
void TeamRetire(TeamClass& team) {EndTeamSupport(team,false);}

void TeamMemberLeft(FootClass& unit,const TeamClass& team) {if(unit.AISupport.team==team.Fetch_ID()) ClearSupport(unit);}
