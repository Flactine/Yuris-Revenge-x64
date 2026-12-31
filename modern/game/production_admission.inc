// SPDX-License-Identifier: GPL-3.0-or-later
// House AI owns both the defense request and aircraft candidate selection.
#include "extensions/yrpp_b_native.h"
#include "production_plot.h"
namespace ProductionAdmission {
bool Enabled()
{
    return GameExtensions::RulesActive() && GameExtensions::TechnoPolicy::Available();
}
// A virtual aircraft reserves the actual output type's return requirement.
// A jumpjet with no airport-bound return contract is explicitly a sortie;
// a native-airport unit with an explicit Dock list shares the same pools.
static const TechnoTypeClass* DockType(const TechnoTypeClass& requested)
{
    const TechnoTypeClass* type=&requested;
    if (const auto* proxy=GameExtensions::AirportExit::Proxy(type)) type=proxy;
    if (!type->Dock.Count()) return nullptr;
    if (type->Fetch_RTTI()==RTTI_AIRCRAFTTYPE)
        return static_cast<const AircraftTypeClass*>(type)->IsAirportBound ? type:nullptr;
    return type->Fetch_RTTI()==RTTI_UNITTYPE && GameExtensions::Airport::Native(*type) ? type:nullptr;
}
static bool NeedsDock(const TechnoTypeClass& type) {return DockType(type)!=nullptr;}
void Docks::Add(const BuildingClass& site)
{
    if (!site.Class || site.Class->NumberOfDocks<=0 || site.Strength<=0 || !site.IsActive ||
        site.IsInLimbo || site.Get_Mission()==MISSION_CONSTRUCTION ||
        site.Get_Mission()==MISSION_DECONSTRUCTION) return;
    pools[site.Class->HeapID].capacity+=site.Class->NumberOfDocks;
}
void Docks::Reserve(const TechnoTypeClass& requested,int count)
{
    const auto* type=DockType(requested);
    if (count<=0 || !type) return;
    const uint64_t key=(uint64_t(unsigned(type->Fetch_Heap_ID()))<<8)|unsigned(type->Fetch_RTTI());
    auto& entry=demand[key];entry.type=type;
    entry.count=int((std::min)(int64_t(INT_MAX),int64_t(entry.count)+count));
}
void Docks::Observe(const FootClass& unit)
{
    if (unit.IsActive && unit.Strength>0 && !unit.IsInLimbo && !unit.IsALoaner && !unit.Airstrike && unit.TClass)
        Reserve(*unit.TClass,1);
}
void Docks::Observe(const AircraftClass& plane) {Observe(static_cast<const FootClass&>(plane));}
bool Docks::Assign(const TechnoTypeClass& type,bool reserve)
{
    // A flexible A/B aircraft may be moved to B to leave room for an A-only
    // aircraft. Search only compatible pools, each at most once per request.
    // A candidate is a read-only probe. It cannot consume another choice.
    for (int i=0;i<type.Dock.Count();++i) {
        const auto* site=type.Dock[i];
        if (!site) continue;
        const auto it=pools.find(site->HeapID);
        if (it==pools.end() || it->second.visited==attempt) continue;
        auto& pool=it->second;
        pool.visited=attempt;
        if (std::int64_t(pool.assigned.size())<pool.capacity) {
            if (reserve) pool.assigned.push_back(&type);
            return true;
        }
        for (auto& parked:pool.assigned) {
            if (Assign(*parked,reserve)) {
                if (reserve) parked=&type;
                return true;
            }
        }
    }
    return false;
}
bool Docks::Accept(const TechnoTypeClass& requested)
{
    const auto* effective=DockType(requested);
    if (!effective) return true;
    const auto& type=*effective;
    if (!prepared) {
        prepared=true;
        // Aggregate by stable type index. Storage grows with actual demand,
        // never an untrusted NumberOfDocks or a large waiting-list count.
        for (const auto& [key,entry]:demand) {
            if (!entry.type) continue;
            for (int i=0;i<entry.count;++i) {
                ++attempt;
                if (!Assign(*entry.type,true)) break;
            }
        }
    }
    ++attempt;
    return Assign(type,false);
}
bool Docks::Allows(const HouseClass& owner,const TechnoTypeClass& type)
{
    if (!NeedsDock(type)) return true;
    if (!prepared) {
        if (!observedUnits) {
            observedUnits=true;
            // Admission only: virtual return-capable units have no existing
            // per-owner flight index. Read their real world/loaner state once.
            for (int i=0;i<Units.Count();++i) if (Units[i] && Units[i]->House==&owner) Observe(*Units[i]);
        }
        BuildingIndex::AvailableDocks(owner,*this);
        ProductionIndex::ReserveAircraft(owner,*this);
    }
    return Accept(type);
}

bool FinalDock(const HouseClass& owner,const TechnoTypeClass& type)
{
    const auto* policy=GameExtensions::Phase3Rules::Base();
    if (owner.Is_Human_Player() || !Enabled() || !NeedsDock(type) ||
        (policy && (policy->present&YR_BASE_RULES_DOCK_GATE) && !policy->dock_gate)) return true;
    // A native restart of the exact suspended product retains its original
    // reservation, including when that product has already become a proxy.
    const auto* existing=owner.Factory_Producing_This(&type);
    if (!existing) existing=owner.Fetch_Factory(type.Fetch_RTTI(),type.Naval,0);
    if (const auto* f=existing; f && f->Is_Suspended()) {
        const auto* product=f->Get_Object();
        if (product && product->IsInLimbo && product->House==&owner &&
            (product->TClass==&type || GameExtensions::AirportExit::Proxy(&type)==product->TClass)) return true;
    }
    Docks docks;
    // Final start transaction only. Native ownership counters omit some
    // unscored/temporary classes and cannot distinguish loaners. No existing
    // per-owner live-aircraft index exposes this return requirement.
    for (int i=0;i<Aircraft.Count();++i) if (Aircraft[i] && Aircraft[i]->House==&owner) docks.Observe(*Aircraft[i]);
    return docks.Allows(owner,type);
}

ExpansionOptions::ExpansionOptions(const HouseClass& h)
    : house(h), owners(h.Class ? AI_Owner_Mask(*h.Class) : 0u) {}

bool ExpansionOptions::Allows(const BuildingTypeClass& type) const
{
    // Normal scripted AI orders can bypass prerequisites. Here the planner
    // is choosing a new building from a list shared by all factions.
    return owners && AI_Base_Matches(*house.Class,owners,type) &&
        house.Check_Build_Options(&type,false,false,true)>0;
}

const BuildingTypeClass* ExpansionOptions::Cheapest(
    const DynamicVectorClass<const BuildingTypeClass*>& list,bool defense) const
{
    // Keep the configured tie order. The deployment pass already visits
    // each candidate once, so filter it before it can win on price.
    const BuildingTypeClass* best=nullptr;
    for (int i=0;i<list.Count();++i) {
        const auto* t=list[i];
        if (!t || (best && t->Cost>=best->Cost) || t->Naval || !Allows(*t)) continue;
        if (defense) {
            const auto* weapon=t->GetWeapon(0)->Weapon;
            if (!weapon || !weapon->Bullet || !weapon->Bullet->IsAntiGround || weapon->Bullet->IsArcing) continue;
        }
        best=t;
    }
    return best;
}

#include "expansion.inc"

// A second deployed yard must not move node zero or the original base.
// Reserve ordinary nodes once on deployment. They use native payment,
// completion, save and placement recovery, including Core handoff.
bool StartExpansion(BuildingClass& yard)
{
    auto* owner=yard.House;
    if (!owner || !owner->IsStarted || owner->ConYards.Count()<2 || !owner->Base.Nodes.Count() ||
        owner->Is_Human_Player() || Session.Type==GAME_NORMAL || !Enabled()) return false;
    const auto* policy=GameExtensions::Phase3Rules::Base();
    const bool forward=GameExtensions::AIField::ForwardActive(*owner);
    if ((!policy || !(policy->present&YR_BASE_RULES_PLANNER) || !policy->planner) && !forward) return false;
    auto& h=*owner;
    if (forward) GameExtensions::AIField::ForwardPlaced(yard);
    h.Expansion={};
    const int requested=h.Planner.demand-1;
    h.Planner.demand=h.Planner.order=0;
    h.Planner.idleAt=0;
    const auto anchor=yard.Get_Cell();
    auto& nodes=h.Base.Nodes;
    int insert=nodes.Count();
    // One plan pass. Repeated packing and unpacking cannot duplicate pending
    // orders. Never splice in front of a paid product of the same type.
    std::vector<int> pending;
    for (int i=0;i<nodes.Count();++i) {
        const auto& node=nodes[i];
        if (node.Type==-2) { insert=i; break; }
        if (node.Type>=0 && !node.Placed) pending.push_back(node.Type);
    }
    const int gap=(std::clamp)(Rule->AIBaseSpacing,0,4);
    const int right=anchor.X+yard.Class->Width()+gap, bottom=anchor.Y+yard.Class->Height(false)+gap;
    Area used[4]{};
    int count=0;
    const ExpansionOptions options(h);
    // Reuse the blocked demand; never buy a duplicate to move a site.
    if (unsigned(requested)<unsigned(BuildingTypes.Count())) {
        const auto* target=BuildingTypes[requested];
        auto* node=h.Base.Next_Buildable(StructType(requested));
        if (target && node && !node->Placed && options.Allows(*target) &&
            !GameExtensions::Core::ReservedNode(h,requested,node->CellID)) {
            const auto at=anchor-Cell(target->Width()+gap,0);
            node->DeferredUntil=0;
            if (ClearPlot(h,*target,at) && h.FUN_0050B760(target,at)) {
                node->CellID=at;
                node->Anchor=yard.Fetch_ID();
                used[count++]={at.X,at.Y,target->Width(),target->Height(false),target};
            }
        }
    }
    auto schedule=[&](const BuildingTypeClass* t) {
        if (!t || count==4 || t->Naval || t->IsWall || t->ToOverlay || t->ToTile || *t->PowersUpBuilding ||
            GameExtensions::Units::Universal(t->Name()) || h.BuildStructure==t->HeapID ||
            DefenseReserved(h,t->HeapID) ||
            std::find(pending.begin(),pending.end(),t->HeapID)!=pending.end() ||
            h.Factory_Producing_This(t) || GameExtensions::Core::PendingYard(h,t->HeapID) ||
            GameExtensions::Lines::HasOrder(h,*t)) return false;
        const int w=t->Width(), height=t->Height(false);
        if (w<=0 || height<=0) return false;
        const int left=anchor.X-gap-w, top=anchor.Y-gap-height;
        const Cell candidates[]={Cell(right,anchor.Y),Cell(anchor.X,bottom),Cell(left,anchor.Y),
            Cell(anchor.X,top),Cell(right,bottom),Cell(left,bottom),Cell(left,top),Cell(right,top)};
        for (const auto at:candidates) {
            if (!Map.In_Radar(at) || !Map.In_Radar(at+Cell(w-1,height-1))) continue;
            bool overlap=false;
            for (int i=0;i<count;++i) {
                const auto& other=used[i];
                if (Conflict({at.X,at.Y,w,height,t},other,gap)) { overlap=true; break; }
            }
            if (overlap || !t->Legal_Placement(at,&h) || !h.FUN_0050B760(t,at)) continue;
            BaseNodeClass node(t->HeapID,at);
            node.Anchor=yard.Fetch_ID();
            if (!nodes.Insert_After(node,insert-1)) return false;
            ++insert;
            used[count++]={at.X,at.Y,w,height,t};
            pending.push_back(t->HeapID);
            return true;
        }
        return false;
    };
    if (GameExtensions::RuleViews::AIMargin(h)<=0) schedule(options.Cheapest(Rule->BuildPower));
    if (auto* refinery=options.Cheapest(Rule->BuildRefinery)) {
        // One bounded ore check per deployment, independent of map area.
        bool ore=false;
        for (int y=-10;y<=10 && !ore;++y) for (int x=-10;x<=10;++x) {
            const auto at=anchor+Cell(x,y);
            if (Map.In_Radar(at) && Map[at].Tiberium_Value()>0) { ore=true; break; }
        }
        if (ore) schedule(refinery);
    }
    schedule(options.Cheapest(h.Base_Defenses(),true));
    if (forward) {
        // An outpost needs local reinforcement infrastructure even when the
        // original base already owns the same factories.
        schedule(options.Cheapest(Rule->BuildBarracks));
        if (count<4) schedule(options.Cheapest(Rule->BuildWeapons));
        return true;
    }
    if ((!h.InfantryFactories && schedule(options.Cheapest(Rule->BuildBarracks))) ||
        (!h.UnitFactories && schedule(options.Cheapest(Rule->BuildWeapons))) ||
        (!h.AircraftFactories && schedule(options.Cheapest(Rule->BuildHelipad)))) return true;
    if (auto* tech=options.Cheapest(Rule->BuildTech); tech && !h.ABQuantity.Peek(tech->HeapID) && schedule(tech)) return true;
    for (auto* t:superSites) if (Wants(h,*t,options) && schedule(t)) break;
    return true;
}

bool DefenseReserved(const HouseClass& h,int type)
{
    const auto* f=h.Primary_ForDefenses;
    if (!f || h.Is_Human_Player() || !Enabled()) return false;
    const auto* product=f->Get_Object();
    return product && product->House==&h && product->Fetch_RTTI()==RTTI_BUILDING &&
        product->TClass && product->TClass->Fetch_Heap_ID()==type;
}
bool TryDefense(HouseClass& h,int type,int ordinal)
{
    if (h.Is_Human_Player() || !h.IsStarted || h.IsDefeated ||
        unsigned(type)>=unsigned(BuildingTypes.Count())) return false;
    const auto* part=BuildingTypes[type];
    if (!part || part->BuildCat!=5) return false;
    if (!GameExtensions::AIField::AllowBuilding(h,*part)) return true;
    // A veto consumes this candidate even without a separate defense queue.
    // Returning false would let the caller issue the same BuildStructure order.
    const YR_BPlanV1 plan{-1,0,0,0,YR_TECHNO_BUILDING,type,1};
    if (!GameExtensions::Battle::Plan(YR_B_PRODUCTION,&h,plan,1,0,1)) return true;
    if (!Enabled() || (part->ToOverlay && !part->IsWall) ||
        *part->PowersUpBuilding || GameExtensions::Units::Universal(part->Name()) ||
        GameExtensions::Site::Enabled(h,*part) || GameExtensions::Core::Limited(h,*part)) return false;
    if (h.Primary_ForDefenses || ProductionIndex::DefenseBusy(h)) return true;
    const int balance=h.Available_Money();
    if (!GameExtensions::B2::Choose(YR_B2_DEFENSE_FUNDS,h.HeapID,type,balance,0,balance>10) ||
        h.Can_Build(part,false,false)<=0) return false;
    if (ordinal<0) ordinal=h.Base.Next_Buildable_Index(StructType(type));
    if (unsigned(ordinal)>=unsigned(h.Base.Nodes.Count()) || h.Base.Nodes[ordinal].Type!=type) return false;
    const auto identity=h.Base.Nodes[ordinal];
    const int nodeCount=h.Base.Nodes.Count();
    // Use the native primary combat queue. The order, payment, refund and
    // producer references already participate in normal save and teardown.
    const auto result=h.Begin_Production(RTTI_BUILDINGTYPE,type,part->Naval,false);
    GameExtensions::Battle::Plan(YR_B_ORDER_RESULT,&h,plan,int(result),int(result),int(result));
    if (result==PROD_OK && DefenseReserved(h,type)) {
        if (h.Base.Nodes.Count()==nodeCount && h.Base.Nodes[ordinal].Type==identity.Type &&
            h.Base.Nodes[ordinal].CellID==identity.CellID && h.Base.Nodes[ordinal].Attempts==identity.Attempts &&
            h.Base.Nodes[ordinal].Placed==identity.Placed && !h.Base.Nodes[ordinal].DefenseOrder)
            h.Base.Nodes[ordinal].DefenseOrder=h.Primary_ForDefenses->Fetch_ID();
        else h.Abandon_Production(RTTI_BUILDINGTYPE,type,part->Naval,true);
    }
    return result==PROD_OK;
}
void AdvanceDefense(HouseClass& h)
{
    if (!Enabled() || h.Is_Human_Player()) return;
    auto* factory=h.Primary_ForDefenses;
    if (!factory) {
        if (!h.Planner.generated || !h.IsStarted || h.IsDefeated || !h.ConYards.Count() ||
            Session.Type!=GAME_SKIRMISH || ((unsigned(Frame)+unsigned(h.HeapID))&7u)) return;
        // Review a rotating bounded window once per eight frames. A full
        // collection query would duplicate the ordinary planner every tick.
        int count=h.Base.Nodes.Count();
        // STOP is semantic, not a candidate. This infrequent prefix check
        // prevents a rotating window from crossing a scripted plan boundary.
        for (int i=0;i<count;++i) if (h.Base.Nodes[i].Type==-2) {count=i;break;}
        if (!count) return;
        const int start=int((unsigned(Frame)/8u+unsigned(h.HeapID))%unsigned(count));
        for (int n=0;n<(std::min)(count,16);++n) {
            const int ordinal=(start+n)%count;
            auto& node=h.Base.Nodes[ordinal];
            if (node.Type<0) continue;
            node.DefenseOrder=0; // lane is empty; retire any stale loaded claim
            const int id=int(node.Type);
            if (unsigned(id)>=unsigned(BuildingTypes.Count())) continue;
            const auto* t=BuildingTypes[id];
            if (!t || t->BuildCat!=5 || t->Naval || node.DefenseOrder ||
                h.Base.Is_Built(ordinal) || h.BuildStructure==id ||
                (node.DeferredUntil && int(unsigned(Frame)-unsigned(node.DeferredUntil))<0 &&
                    node.Roster==h.Buildings.Count()) ||
                GameExtensions::Core::ReservedNode(h,id,node.CellID) ||
                !GameExtensions::TechRoutes::Allows(h,*t) || h.Can_Build(t,false,false)<=0) continue;
            TryDefense(h,id,ordinal);
            // A callback can edit the native plan even after a veto. Resume
            // from a fresh bounded window on the next scheduled review.
            return;
        }
        return;
    }
    auto* product=factory->Get_Object();
    if (!product || !product->IsInLimbo || product->Fetch_RTTI()!=RTTI_BUILDING || product->House!=&h) return;
    auto* item=static_cast<BuildingClass*>(product);
    auto* type=item->Class;
    if (!type || type->BuildCat!=5 || GameExtensions::Core::AwaitingExit(*factory)) return;
    const auto cancel=[&] { h.Abandon_Production(RTTI_BUILDINGTYPE,type->HeapID,type->Naval,true); };
    if (h.IsDefeated || !h.ConYards.Count()) { cancel(); return; }
    if (!factory->Has_Completed() || GameExtensions::Placing::Waiting(*item)) return;
    // Resolve the plan again after a load or base change. Never keep a node
    // pointer over a placement, which can reallocate or remove base nodes.
    BaseNodeClass* node=nullptr;
    // Find only this factory's exact reservation; equal adjacent types are
    // independent orders. The marker moves with the native saved node.
    for (int i=0;i<h.Base.Nodes.Count();++i) {
        auto& candidate=h.Base.Nodes[i];
        if (candidate.DefenseOrder==factory->Fetch_ID() && candidate.Type==type->HeapID) {
            node=&candidate; break;
        }
    }
    if (!node) { cancel(); return; }
    Cell cell=node->CellID;
    if (node->TemporaryWave) {
        if (!GameExtensions::AIField::DefensePlacement(h,*type,cell)) return;
    }
    if (cell==CELL_NONE || cell==Cell(-1,-1) || !Map.In_Radar(cell) || !type->Legal_Placement(cell,&h))
        cell=h.Where_To_Place_Building(type,HouseClass::Base_Cell_Weight_By_Distance,-1);
    else if (!GameExtensions::Battle::ProposeSite(h,*type,cell) &&
        !GameExtensions::Battle::AllowSite(h,*type,cell))
        cell=CELL_NONE;
    if (cell!=CELL_NONE && cell!=Cell(-1,-1) && Map.In_Radar(cell) && type->Legal_Placement(cell,&h)) {
        node->CellID=cell;
        if (h.Place_Object(RTTI_BUILDING,type->HeapID,type->Naval,cell)) return;
        if (h.Primary_ForDefenses!=factory || factory->Get_Object()!=product || GameExtensions::Placing::Waiting(*item)) return;
    }
    node=nullptr;
    for (int i=0;i<h.Base.Nodes.Count();++i) {
        auto& candidate=h.Base.Nodes[i];
        if (candidate.DefenseOrder==factory->Fetch_ID() && candidate.Type==type->HeapID) {node=&candidate;break;}
    }
    if (!node || h.Base.FailedToPlaceNode(node)>Rule->MaximumBuildingPlacementFailures) cancel();
}
}
