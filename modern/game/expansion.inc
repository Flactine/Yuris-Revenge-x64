// SPDX-License-Identifier: GPL-3.0-or-later
// Included in ProductionAdmission. No unit or map pointer survives a tick.
static int probeFrame=-1, probes{},stall=900,retry=300;
static bool compact=true;
static YR_ExpansionPlanV1 priorities{};
void ConfigurePlanning(CCINIClass* rules,CCINIClass* map)
{
    priorities={sizeof(priorities),900,300,1,
        {YR_B2_SUPER,YR_B2_WEAPONS,YR_B2_HELIPAD,YR_B2_BARRACKS,YR_B2_NAVAL}};
    if (const auto* api=GameExtensions::B2::AI(); api && api->expansion) {
        GameExtensions::ConfigView view(map,nullptr);
        auto plan=priorities;
        if (api->expansion(&view,&plan)==1 && GameExtensions::TechRoutes::ValidPlan(plan)) {
            priorities=plan;
            stall=plan.stall;
            retry=plan.retry;
            compact=plan.compact!=0;
            return;
        }
    }
    auto setting=[&](const char* name,int value) {
        if (rules) value=rules->Get_Int("AI",name,value);
        return map ? map->Get_Int("AI",name,value) : value;
    };
    stall=std::clamp(setting("AI.BuildingPlanner.ExpansionStallDelay",900),150,18000);
    retry=std::clamp(setting("AI.BuildingPlanner.RetryDelay",300),30,3600);
    constexpr auto key="AI.BuildingPlanner.Compact";
    compact=!rules || rules->Get_Bool("AI",key,true);
    if (map) compact=map->Get_Bool("AI",key,compact);
}
static bool Adaptive(const HouseClass& h)
{
    if (!h.Planner.generated || !h.IsStarted || h.IsDefeated || h.Is_Human_Player() ||
        Session.Type!=GAME_SKIRMISH || !Enabled()) return false;
    const auto* p=GameExtensions::Phase3Rules::Base();
    return p && (p->present&YR_BASE_RULES_PLANNER) && p->planner;
}
static bool MayExpand()
{
    const auto* p=GameExtensions::Phase3Rules::Base();
    return p && (!(p->present&YR_BASE_RULES_EXPAND) || p->expand);
}
static int Budget()
{
    const auto* p=GameExtensions::Phase3Rules::Base();
    return p && (p->present&YR_BASE_RULES_EXPANSION_BUDGET) ? p->expansion_budget : 16;
}
static int Cooldown()
{
    const auto* p=GameExtensions::Phase3Rules::Base();
    return p && (p->present&YR_BASE_RULES_RETRY_DELAY) ? p->retry_delay : 900;
}
static std::vector<const BuildingTypeClass*> superSites;
void ResetPlanning()
{
    probeFrame=-1;
    probes=0;
    superSites.clear();
    priorities={};
    stall=900;
    retry=300;
    compact=true;
}
void AddSuper(const BuildingTypeClass& t)
{
    if (t.SuperWeapon!=SUPER_NONE || t.SuperWeapon2!=SUPER_NONE || t.ExtraSupers.Count())
        superSites.push_back(&t);
}
bool TakeProbe(int frame,int limit)
{
    if (frame!=probeFrame) { probeFrame=frame; probes=0; }
    if (probes>=limit) return false;
    ++probes;
    return true;
}
bool AutoDeployAllowed()
{
    const auto* p=GameExtensions::Phase3Rules::Base();
    return !p || !(p->present&YR_BASE_RULES_AUTO_DEPLOY) || p->auto_deploy;
}
Cell ProbeCell(const Cell& origin,int index)
{
    // Interleave the four sides of each ring. Sampling at three-cell
    // intervals leaves a yard-sized gap between successive candidates.
    int radius=4;
    while (index>=8*radius) { index-=8*radius; ++radius; }
    const int r=3*radius, n=3*(index/4-radius);
    switch (index&3) {
    case 0: return origin+Cell(n,-r);
    case 1: return origin+Cell(r,n);
    case 2: return origin+Cell(-n,r);
    default:return origin+Cell(-r,-n);
    }
}
static bool ClearPlot(HouseClass& h,const BuildingTypeClass& t,Cell at)
{
    return Map.In_Radar(at) && Map.In_Radar(at+Cell(t.Width()-1,t.Height(false)-1)) &&
        t.Legal_Placement(at,&h);
}
static bool Supports(HouseClass& h,const UnitTypeClass& vehicle,int zone,Cell at)
{
    auto& t=*vehicle.DeploysInto;
    if (!Map.In_Radar(at) || !Map.Is_Valid(at) || Map[at].IsUnderBridge || zone<0 ||
        !Map[at].Is_Clear_To_Move(vehicle.Speed,false,false,zone,vehicle.MZone)) return false;
    const auto top=t.Width()>2 || t.Height(false)>2 ? at-Cell(1,1) : at;
    if (!ClearPlot(h,t,top)) return false;
    // Reserve separate footprints. Do not count the same empty strip as
    // both power and refinery space.
    const int gap=(std::clamp)(Rule->AIBaseSpacing,0,4);
    auto* power=h.Get_First_Ownable(Rule->BuildPower);
    auto* refinery=h.Get_First_Ownable(Rule->BuildRefinery);
    if (power && !ClearPlot(h,*power,top+Cell(t.Width()+gap,0))) return false;
    if (refinery && !ClearPlot(h,*refinery,top+Cell(0,t.Height(false)+gap))) return false;
    const auto* target=h.Planner.demand ? BuildingTypes[h.Planner.demand-1] : h.Get_First_Ownable(Rule->BuildWeapons);
    return !target || ClearPlot(h,*target,top-Cell(target->Width()+gap,0));
}
static bool SupportsYard(UnitClass& u,Cell at)
{
    Cell from=u.Get_Cell();
    return Map.In_Radar(from) && Supports(*u.House,*u.Class,Map.Get_Cell_Zone(&from,u.Class->MZone,u.IsOnBridge),at);
}
bool PlanExpansion(UnitClass& u,bool scripted)
{
    if (!u.Class || !u.Class->DeploysInto || !u.Class->DeploysInto->IsConstructionYard ||
        !u.House || u.House->Is_Human_Player() || !u.House->IsStarted || u.House->IsDefeated ||
        !u.House->ConYards.Count() || !u.IsActive || u.IsInLimbo || !u.Strength || u.IsInTransport ||
        u.IsDeactivated() || Session.Type!=GAME_SKIRMISH || !Enabled()) return false;
    const bool forward=!scripted && GameExtensions::AIField::ForwardActive(*u.House);
    const YR_BaseRulesDataV1 fallback{};
    const auto* p=GameExtensions::Phase3Rules::Base();
    if ((!p || !(p->present&YR_BASE_RULES_PLANNER) || !p->planner) && !forward) return false;
    if (!p) p=&fallback;
    if ((p->present&YR_BASE_RULES_EXPAND) && !p->expand) return false;
    auto& s=u.House->Expansion;
    auto& planner=u.House->Planner;
    if (!scripted && !forward && (!planner.demand || !Adaptive(*u.House))) return false;
    if (s.vehicle && (Frame<s.last || std::int64_t(Frame)-s.last>90)) s={};
    if (s.vehicle && s.vehicle!=u.Fetch_ID()) return false;
    // A script can replace this vehicle's marker without changing its ID.
    // Dropping our search must not extend or cancel the replacement.
    if (s.step<0 && u.AutoDeployCell && (!s.vehicle || !s.preferred || u.AutoDeployCell!=s.preferred ||
        u.AutoDeployOwner!=u.House->Fetch_ID() || u.DeploySiteOnly)) {
        s={};
        return false;
    }
    if (s.vehicle && s.team!=int(scripted)) {
        if (s.step<0) u.AutoDeployCell=0;
        s={}; return false;
    }
    const auto idle=[&] {
        const auto m=u.Get_Mission();
        return !u.NavCom && !u.TarCom && !u.AutoDeployCell && u.MissionQueue==MISSION_NONE &&
            (m==MISSION_NONE || m==MISSION_GUARD || m==MISSION_GUARD_AREA);
    };
    const auto pause=[&] {
        s={};
        s.next=int(unsigned(Frame)+unsigned((p->present&YR_BASE_RULES_RETRY_DELAY) ? p->retry_delay : 900));
    };
    const auto unpack=[](int code){ return Cell((code-1)%MAP_CELL_W,(code-1)/MAP_CELL_W); };
    const auto pack=[](Cell cell){ return 1+cell.Y*MAP_CELL_W+cell.X; };
    if (s.step<0) {
        s.last=Frame;
        if (u.AutoDeployCell) {
            const int at=pack(u.Get_Cell());
            if (planner.lastCell!=at) {
                planner.lastCell=at; planner.lastProgress=Frame;
                u.AutoDeployDeadline=unsigned(Frame)+unsigned(stall);
            }
            if (std::int64_t(Frame)-planner.lastProgress<stall) return true;
            u.AutoDeployCell=0;
            u.Assign_Destination(nullptr);
            u.QueueMission(MISSION_GUARD,false);
        }
        pause();
        return false;
    }
    if (!idle()) { if (s.vehicle) s={}; return false; }
    if (!s.vehicle) {
        if (s.next && int(unsigned(Frame)-unsigned(s.next))<0) return false;
        auto* yard=u.House->ConYards[0];
        if (!yard || !Map.In_Radar(yard->Get_Cell())) return false;
        const int validated=planner.order==u.Class->HeapID+1 ? s.preferred :
            forward ? u.House->AIForward.preferred:0;
        planner.order=0;
        const Cell origin=forward ? GameExtensions::AIField::ForwardOrigin(*u.House,yard->Get_Cell()):yard->Get_Cell();
        s={u.Fetch_ID(),validated ? 1024 : 0,pack(origin),validated,0,Frame,int(scripted)};
    }
    s.last=Frame;
    const int budget=(p->present&YR_BASE_RULES_EXPANSION_BUDGET) ? p->expansion_budget : 16;
    const auto* policy=GameExtensions::B2::AI();
    // The cap is global. A partial pass keeps its exact next candidate.
    for (int i=0;i<4 && s.step<1024;++i) {
        if (!TakeProbe(Frame,budget)) return true;
        const auto cell=ProbeCell(unpack(s.origin),s.step++);
        if (!SupportsYard(u,cell) || (forward && !GameExtensions::AIField::ForwardSiteAllowed(*u.House,cell))) continue;
        int ore=0;
        for (const auto delta:{Cell(-5,0),Cell(5,0),Cell(0,5),Cell(0,-5)}) {
            const Cell at=cell+delta;
            if (Map.In_Radar(at) && (ore=Map[at].Tiberium_Value())>0) break;
        }
        const int choice=GameExtensions::TechRoutes::Site(policy,u.House->HeapID,cell.X,cell.Y,
            (std::max)(0,ore),s.preferred!=0);
        if (choice!=YR_B2_SKIP) s.preferred=pack(cell);
        if (choice==YR_B2_COMMIT) { s.step=1024; break; }
    }
    if (s.step<1024) return true;
    if (!s.preferred) { pause(); return false; }
    if (!TakeProbe(Frame,budget)) return true;
    auto target=unpack(s.preferred);
    if (!SupportsYard(u,target) || (forward && !GameExtensions::AIField::ForwardSiteAllowed(*u.House,target))) { pause(); return false; }
    if (forward) GameExtensions::AIField::ForwardSite(*u.House,target);
    u.Plan_Deploy(target,unsigned(stall));
    planner.lastCell=pack(u.Get_Cell());
    planner.lastProgress=Frame;
    if (!u.AutoDeployCell) { pause(); return false; }
    s.step=-1;
    if (forward) GameExtensions::AIField::ForwardStarted(u);
    u.Assign_Destination(&Map[target],true);
    u.QueueMission(MISSION_MOVE,false);
    return true;
}
// Called only after the normal placement ranking has exhausted its sites.
static void Exhausted(HouseClass& h,const BuildingTypeClass& type)
{
    if (!Adaptive(h) || type.IsWall || type.IsGate || type.IsCloakGenerator || type.ToOverlay ||
        type.ToTile || type.Naval || *type.PowersUpBuilding || !h.ConYards.Count()) return;
    auto* node=h.Base.Next_Buildable(type.HeapID);
    if (!node || node->Placed || GameExtensions::Core::ReservedNode(h,node->Type,node->CellID)) return;
    node->DeferredUntil=int(unsigned(Frame)+unsigned(retry));
    node->Roster=h.Buildings.Count();
    if (MayExpand() && !h.Planner.demand) {
        const auto* api=GameExtensions::B2::AI();
        int32_t want=-1;
        if (api && api->demand && api->demand(h.HeapID,type.HeapID,node->Roster,&want)==1 && want==0) return;
        h.Planner.demand=type.HeapID+1;
    }
}
static bool Wants(const HouseClass& h,const BuildingTypeClass& type,const ExpansionOptions& options)
{
    const auto level=unsigned(h.AI_Difficulty());
    if (level>=3 || !type.CanAIBuildThis) return false;
    const int64_t target=int64_t((std::max)(1,type.AIBuildCounts[level]))+(std::max)(0,type.AIExtraCounts[level]);
    return h.ABQuantity.Peek(type.HeapID)<target && !GameExtensions::Core::PendingYard(h,type.HeapID) &&
        options.Allows(type);
}
// Only at the end of an automatically generated plan, never past a script stop.
static BaseNodeClass* Supplement(HouseClass& h)
{
    auto& p=h.Planner;
    if (!Adaptive(h) || h.AIProduction[0] || (p.idleAt && int(unsigned(Frame)-unsigned(p.idleAt))<0)) return nullptr;
    p.idleAt=int(unsigned(Frame)+unsigned(retry));
    const ExpansionOptions options(h);
    auto add=[&](const BuildingTypeClass* t)->BaseNodeClass* {
        if (!t || !Wants(h,*t,options) || (t->Naval && (!h.NodeLogic_1F0 || !h.FirstBuildableFromArray(Rule->Shipyard))) ||
            h.Base.Next_Buildable(t->HeapID) || h.Factory_Producing_This(t) ||
            GameExtensions::Lines::HasOrder(h,*t)) return nullptr;
        if (!h.Base.Nodes.Add(BaseNodeClass(t->HeapID,CELL_NONE))) return nullptr;
        return &h.Base.Nodes[h.Base.Nodes.Count()-1];
    };
    // Same candidate lists and short circuit as before. Only examine each
    // enabled group once per idle retry, in the configured order.
    const auto lists={&Rule->BuildWeapons,&Rule->BuildHelipad,&Rule->BuildBarracks,&Rule->BuildNavalYard};
    for (int group:priorities.order) {
        if (group==YR_B2_SUPER) {
            for (auto* t:superSites) if (auto* n=add(t)) return n;
        } else if (group>0) {
            const auto* list=lists.begin()[group-1];
            for (int i=0;i<list->Count();++i) if (auto* n=add((*list)[i])) return n;
        }
    }
    return nullptr;
}
void AdvanceExpansion(HouseClass& h)
{
    auto& p=h.Planner;
    auto& s=h.Expansion;
    const bool forward=GameExtensions::AIField::ForwardActive(h);
    if ((!p.demand && !forward) || (!Adaptive(h) && !forward) || (!MayExpand() && !forward) || !h.ConYards.Count()) return;
    if (s.vehicle) {
        if (Frame>=s.last && std::int64_t(Frame)-s.last<=90) return;
        s={};
    }
    if (s.next && int(unsigned(Frame)-unsigned(s.next))<0) return;
    const auto pause=[&] {
        p.order=0;
        s={};
        s.next=int(unsigned(Frame)+unsigned(Cooldown()));
    };
    // Recheck the exact original demand before spending. A temporarily
    // blocked site may already have recovered while another order ran.
    const auto* target=unsigned(p.demand-1)<unsigned(BuildingTypes.Count()) ? BuildingTypes[p.demand-1]:nullptr;
    if (!forward && (!target || !h.Base.Next_Buildable(target->HeapID))) { p.demand=0; pause(); return; }
    const auto* unit=h.Get_First_Ownable(Rule->BaseUnit);
    if (!unit || unit->Naval || !unit->DeploysInto || !unit->DeploysInto->IsConstructionYard) { pause(); return; }
    if (p.order) {
        // Once a stage was observed, lastCell is the factory ID until delivery.
        // Never transfer cancellation rights to a replacement after restore.
        if (p.order!=unit->HeapID+1 || (h.BuildUnit!=UNIT_NONE && h.BuildUnit!=unit->HeapID)) {
            pause(); return;
        }
        auto* f=h.AIProduction[3];
        if (f && f->Get_House()==&h && f->Get_Object() && f->Get_Object()->TClass==unit) {
            const int stage=f->Completion();
            if (f->Get_Object()->House!=&h || (p.stage<0 ? (p.stage!=-1 || p.lastCell!=-1) :
                (p.lastCell!=f->Fetch_ID() || stage<p.stage))) { pause(); return; }
            if (p.stage!=stage) {
                p.stage=stage; p.lastCell=f->Fetch_ID(); p.lastProgress=Frame;
            }
            if (std::int64_t(Frame)-p.lastProgress>=stall) {
                if (f->Fetch_ID()==p.lastCell && !f->Has_Completed() && h.BuildUnit==unit->HeapID)
                    f->Abandon();
                pause();
            }
        } else if (std::int64_t(Frame)-p.lastProgress>=stall) {
            if (!f && p.stage==-1 && p.lastCell==-1 && h.BuildUnit==unit->HeapID &&
                !h.UQuantity.Peek(unit->HeapID) && !h.Factory_Producing_This(unit) &&
                !GameExtensions::Lines::HasOrder(h,*unit)) h.BuildUnit=UNIT_NONE;
            pause();
        }
        return;
    }
    // Busy, queued and already delivered base vehicles all veto a duplicate.
    for (int i=0;i<Rule->BaseUnit.Count();++i) {
        const auto* t=Rule->BaseUnit[i];
        if (t && (h.UQuantity.Peek(t->HeapID)>0 || h.AUQuantity.Peek(t->HeapID)>0 ||
            h.BuildUnit==t->HeapID || h.Factory_Producing_This(t) || GameExtensions::Lines::HasOrder(h,*t))) return;
    }
    if (h.BuildUnit!=UNIT_NONE || h.AIProduction[3]) return;
    const auto* power=h.Get_First_Ownable(Rule->BuildPower);
    const auto* refinery=h.Get_First_Ownable(Rule->BuildRefinery);
    if (h.Can_Build(unit,false,false)<=0 || int64_t(unit->Cost_Of(&h))+
        (power ? power->Cost_Of(&h) : 0)+(refinery ? refinery->Cost_Of(&h) : 0)>h.Available_Money()) { pause(); return; }
    const auto factory=BuildingIndex::NextFactory(&h,RTTI_UNITTYPE,false,0);
    if (!factory || !factory.Building->Class || !h.ConYards[0]) { pause(); return; }
    const auto from=factory.Building->Get_Cell();
    const auto* door=factory.Building->Class;
    int zone=-1;
    for (const auto d:{Cell(0,door->Height(false)),Cell(door->Width(),0),Cell(-1,0),Cell(0,-1)}) {
        const Cell at=from+d;
        if (Map.In_Radar(at) && (zone=Map.Get_Cell_Zone(&at,unit->MZone,false))>=0) break;
    }
    if (zone<0) { pause(); return; }
    const auto anchor=forward ? GameExtensions::AIField::ForwardOrigin(h,h.ConYards[0]->Get_Cell()):h.ConYards[0]->Get_Cell();
    for (int i=0;i<16 && s.step<1024;++i) {
        if (!TakeProbe(Frame,Budget())) return;
        const auto at=ProbeCell(anchor,s.step++);
        if (!Supports(h,*unit,zone,at) || (forward && !GameExtensions::AIField::ForwardSiteAllowed(h,at))) continue;
        if (!GameExtensions::AIField::PlanningBudget(h,(std::max)(0,unit->Cost_Of(&h)),
            (power ? (std::max)(0,power->Cost_Of(&h)):0)+(refinery ? (std::max)(0,refinery->Cost_Of(&h)):0))) return;
        s.preferred=1+at.Y*MAP_CELL_W+at.X;
        if (forward) GameExtensions::AIField::ForwardSite(h,at);
        p.order=unit->HeapID+1; p.stage=-1; p.lastProgress=Frame; p.lastCell=-1;
        h.BuildUnit=unit->HeapID;
        GameExtensions::AIField::Receipt(h,2,true);
        return;
    }
    if (s.step>=1024) pause();
}
void LostYard(HouseClass& h,int id)
{
    if (!Enabled() || h.Is_Human_Player()) return;
    // Only on removal/transfer of a yard. Release unbuilt reservations to
    // the native base planner. A paid product remains in its original lane.
    for (int i=0;i<h.Base.Nodes.Count();++i) {
        auto& node=h.Base.Nodes[i];
        if (node.Anchor!=id) continue;
        node.Anchor=-1;
        if (!node.Placed && !GameExtensions::Core::ReservedNode(h,node.Type,node.CellID)) {
            node.CellID=CELL_NONE;
            node.Attempts=0;
        }
    }
}
