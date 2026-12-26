// SPDX-License-Identifier: GPL-3.0-or-later
// Reuses native expansion orders and deployment; only the requested site and
// task ownership are additional. No DLL or private object layout is borrowed.
namespace GameExtensions::AIField {
namespace {
const HouseClass* ForwardEnemy(const HouseClass& h) {
    const auto* enemy=unsigned(h.AIForward.enemy)<unsigned(Houses.Count()) ? Houses[h.AIForward.enemy]:nullptr;
    return enemy && !enemy->IsDefeated && enemy->Class && !enemy->Class->IsMultiplayPassive && !h.Is_Ally(enemy) ? enemy:nullptr;
}
int64_t ForwardDistance(Cell a,Cell b) {const int64_t x=int(a.X)-b.X,y=int(a.Y)-b.Y;return x*x+y*y;}
}
bool ForwardActive(const HouseClass& h) {
    const auto& s=h.AIForward;const auto* rules=Phase3Rules::Base();
    return config.mode==2 && config.forward_bases && Active(&h) && h.Planner.generated && !h.Planner.demand &&
        (s.phase==1 || s.phase==2) && ForwardEnemy(h) &&
        (!rules || !(rules->present&YR_BASE_RULES_EXPAND) || rules->expand);
}
Cell ForwardOrigin(const HouseClass& h,const Cell& fallback) {
    if (!ForwardActive(h)) return fallback;
    const Cell at(h.AIForward.origin_x,h.AIForward.origin_y);return Map.Is_Valid(at) && Map.In_Radar(at) ? at:fallback;
}
bool ForwardSiteAllowed(const HouseClass& h,const Cell& at) {
    if (!ForwardActive(h) || !Map.Is_Valid(at) || !Map.In_Radar(at) || !h.ConYards.Count()) return false;
    const auto& s=h.AIForward;const Cell goal(s.goal_x,s.goal_y);Cell base=CELL_NONE;
    int64_t nearest=INT64_MAX;
    for (int i=0;i<h.ConYards.Count();++i) {
        const auto* yard=h.ConYards[i];if (!Live(yard) || yard->IsInLimbo) continue;
        const auto distance=ForwardDistance(yard->Get_Cell(),goal);
        if (distance<nearest) {nearest=distance;base=yard->Get_Cell();}
    }
    if (base==CELL_NONE) return false;
    const auto distance=ForwardDistance(at,goal),original=ForwardDistance(base,goal);
    // Stay outside immediate enemy foundations and make measurable forward
    // progress. Native Supports validates path zone and expansion footprints.
    return distance>=12*12 && distance+8*8<original && ForwardDistance(at,base)>=12*12;
}
void ForwardSite(HouseClass& h,const Cell& at) {
    if (ForwardActive(h)) h.AIForward.preferred=1+at.Y*MAP_CELL_W+at.X;
}
void ForwardStarted(UnitClass& vehicle) {
    if (!vehicle.House || !ForwardActive(*vehicle.House)) return;
    auto& s=vehicle.House->AIForward;s.phase=2;s.vehicle=vehicle.Fetch_ID();s.progress=Frame;
    const Cell at=vehicle.Get_Cell();s.last_cell=1+at.Y*MAP_CELL_W+at.X;
}
void ForwardPlaced(BuildingClass& yard) {
    if (!yard.House || !ForwardActive(*yard.House) || !yard.Class || !yard.Class->IsConstructionYard) return;
    auto& s=yard.House->AIForward;
    const Cell expected=s.preferred>0 ? Cell((s.preferred-1)%MAP_CELL_W,(s.preferred-1)/MAP_CELL_W):Cell(s.origin_x,s.origin_y);
    if (ForwardDistance(yard.Get_Cell(),expected)>4*4) return;
    s.phase=3;s.vehicle=0;s.progress=Frame;s.retry=Frame>INT_MAX-1800 ? INT_MAX:Frame+1800;
    YR::DebugLog::Write("[AI.Forward] phase=yard-placed house=%d task=%llu yard=%d x=%d y=%d",yard.House->Fetch_ID(),
        static_cast<unsigned long long>(s.task),yard.Fetch_ID(),yard.Get_Cell().X,yard.Get_Cell().Y);
}
void FrontlineTick(HouseClass& h) {
    if (config.mode!=2 || !config.forward_bases || !Active(&h) || !h.Planner.generated) return;
    auto& s=h.AIForward;
    if (s.phase && !ForwardEnemy(h)) {s.phase=0;s.retry=Frame>INT_MAX-300 ? INT_MAX:Frame+300;return;}
    if (!h.ConYards.Count() || h.Planner.demand) return;
    if (s.phase==1 || s.phase==2) {
        const Cell expected=s.preferred>0 ? Cell((s.preferred-1)%MAP_CELL_W,(s.preferred-1)/MAP_CELL_W):Cell(s.origin_x,s.origin_y);
        // Only this owner's construction-yard roster, during an active plan.
        for (int i=0;i<h.ConYards.Count();++i) {
            auto* yard=h.ConYards[i];
            if (Live(yard) && !yard->IsInLimbo && ForwardDistance(yard->Get_Cell(),expected)<=4*4) {ForwardPlaced(*yard);return;}
        }
        if (s.phase==2 && s.vehicle>0) {
            const auto* entry=TargetTracker.Find_Index(s.vehicle);
            const auto* object=entry ? entry->Data:nullptr;
            if (object && object->Is_Techno() && object->Fetch_RTTI()==RTTI_UNIT) {
                const auto* vehicle=static_cast<const UnitClass*>(object);
                if (vehicle->House==&h && Live(vehicle)) {
                    const Cell at=vehicle->Get_Cell();const int packed=1+at.Y*MAP_CELL_W+at.X;
                    if (packed!=s.last_cell) {s.last_cell=packed;s.progress=Frame;}
                }
            }
        }
        // A failed plan never refunds or adopts an unrelated native order.
        // The existing exact factory/vehicle stall handlers retain ownership.
        if (Frame>=s.progress && Frame-s.progress>3600) {s.phase=0;s.retry=Frame+900;}
        return;
    }
    if (s.retry>Frame || h.Planner.order || h.Expansion.vehicle) return;
    const auto* enemy=unsigned(h.Enemy)<unsigned(Houses.Count()) ? Houses[h.Enemy]:nullptr;
    if (!enemy || enemy->IsDefeated || h.Is_Ally(enemy) || !enemy->Class || enemy->Class->IsMultiplayPassive) return;
    const Cell goal=enemy->Get_Base_Center();Cell base=CELL_NONE;int64_t nearest=INT64_MAX;
    if (!Map.Is_Valid(goal) || goal==CELL_NONE) return;
    // Existing forward yards satisfy the request; losing them naturally
    // makes the next retry eligible without an all-building query.
    for (int i=0;i<h.ConYards.Count();++i) {
        const auto* yard=h.ConYards[i];if (!Live(yard) || yard->IsInLimbo) continue;
        const auto distance=ForwardDistance(yard->Get_Cell(),goal);
        if (distance<=28*28) return;
        if (distance<nearest) {nearest=distance;base=yard->Get_Cell();}
    }
    if (base==CELL_NONE || nearest<32*32 || h.AIJobs.next==UINT64_MAX) return;
    const Cell origin(int(base.X)+(int(goal.X)-base.X)*2/3,int(base.Y)+(int(goal.Y)-base.Y)*2/3);
    s={++h.AIJobs.next,1,int(enemy->HeapID),origin.X,origin.Y,goal.X,goal.Y,0,0,Frame,Frame,0,0};
    h.Expansion={};
    YR::DebugLog::Write("[AI.Forward] phase=requested house=%d task=%llu enemy=%d x=%d y=%d",h.Fetch_ID(),
        static_cast<unsigned long long>(s.task),s.enemy,s.origin_x,s.origin_y);
}
void ForwardCRC(const HouseClass& h,CRCEngine& crc) {
    const auto& s=h.AIForward;crc(static_cast<int>(s.task));crc(static_cast<int>(s.task>>32));crc(s.phase);crc(s.enemy);
    crc(s.origin_x);crc(s.origin_y);crc(s.goal_x);crc(s.goal_y);crc(s.preferred);crc(s.vehicle);crc(s.started);
    crc(s.progress);crc(s.retry);crc(s.last_cell);
}
}
