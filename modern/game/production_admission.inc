// SPDX-License-Identifier: GPL-3.0-or-later
// House AI owns both the defense request and aircraft candidate selection.
#include "extensions/yrpp_b_native.h"
#include "production_plot.h"
namespace ProductionAdmission {
bool Enabled()
{
    return GameExtensions::RulesActive() && GameExtensions::TechnoPolicy::Available();
}
static bool NeedsDock(const AircraftTypeClass& type)
{
    return type.IsAirportBound && type.Dock.Count()>0 && !GameExtensions::AirportExit::Proxy(&type);
}
void Docks::Add(const BuildingClass& site)
{
    if (!site.Class || site.Class->NumberOfDocks<=0 || site.Strength<=0 || !site.IsActive ||
        site.IsInLimbo || site.Get_Mission()==MISSION_CONSTRUCTION ||
        site.Get_Mission()==MISSION_DECONSTRUCTION) return;
    pools[site.Class->HeapID].capacity+=site.Class->NumberOfDocks;
}
void Docks::Reserve(const AircraftTypeClass& type,int count)
{
    if (count>0 && NeedsDock(type)) demand[type.HeapID]+=count;
}
void Docks::Observe(const AircraftClass& plane)
{
    if (plane.IsActive && plane.Strength>0 && !plane.IsInLimbo &&
        !plane.IsALoaner && !plane.Airstrike && plane.Class) Reserve(*plane.Class,1);
}
bool Docks::Assign(const AircraftTypeClass& type,bool reserve)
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
bool Docks::Accept(const AircraftTypeClass& type)
{
    if (!NeedsDock(type)) return true;
    if (!prepared) {
        prepared=true;
        // Aggregate by stable type index. Storage grows with actual demand,
        // never an untrusted NumberOfDocks or a large waiting-list count.
        for (const auto& [id,n]:demand) {
            if (unsigned(id)>=unsigned(AircraftTypes.Count()) || !AircraftTypes[id]) continue;
            for (int i=0;i<n;++i) {
                ++attempt;
                if (!Assign(*AircraftTypes[id],true)) break;
            }
        }
    }
    ++attempt;
    return Assign(type,false);
}
bool Docks::Allows(const HouseClass& owner,const AircraftTypeClass& type)
{
    if (!NeedsDock(type)) return true;
    if (!prepared) {
        BuildingIndex::AvailableDocks(owner,*this);
        ProductionIndex::ReserveAircraft(owner,*this);
    }
    return Accept(type);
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
    if (!policy || !(policy->present&YR_BASE_RULES_PLANNER) || !policy->planner) return false;
    auto& h=*owner;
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
    // Reuse the blocked demand; never buy a duplicate to move a site.
    if (unsigned(requested)<unsigned(BuildingTypes.Count())) {
        const auto* target=BuildingTypes[requested];
        auto* node=h.Base.Next_Buildable(StructType(requested));
        if (target && node && !node->Placed && !GameExtensions::Core::ReservedNode(h,requested,node->CellID)) {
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
            DefenseReserved(h,t->HeapID) || h.Can_Build(t,false,false)<=0 ||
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
    auto cheapest=[&](const auto& list,bool defense) {
        const BuildingTypeClass* best=nullptr;
        for (int i=0;i<list.Count();++i) {
            const auto* t=list[i];
            if (!t || (best && t->Cost>=best->Cost) || t->Naval || h.Can_Build(t,false,false)<=0) continue;
            if (defense) {
                const auto* weapon=t->GetWeapon(0)->Weapon;
                if (!weapon || !weapon->Bullet || !weapon->Bullet->IsAntiGround || weapon->Bullet->IsArcing) continue;
            }
            best=t;
        }
        return best;
    };
    if (GameExtensions::RuleViews::AIMargin(h)<=0) schedule(cheapest(Rule->BuildPower,false));
    if (auto* refinery=cheapest(Rule->BuildRefinery,false)) {
        // One bounded ore check per deployment, independent of map area.
        bool ore=false;
        for (int y=-10;y<=10 && !ore;++y) for (int x=-10;x<=10;++x) {
            const auto at=anchor+Cell(x,y);
            if (Map.In_Radar(at) && Map[at].Tiberium_Value()>0) { ore=true; break; }
        }
        if (ore) schedule(refinery);
    }
    schedule(cheapest(h.Base_Defenses(),true));
    if ((!h.InfantryFactories && schedule(cheapest(Rule->BuildBarracks,false))) ||
        (!h.UnitFactories && schedule(cheapest(Rule->BuildWeapons,false))) ||
        (!h.AircraftFactories && schedule(cheapest(Rule->BuildHelipad,false)))) return true;
    if (auto* tech=cheapest(Rule->BuildTech,false); tech && !h.ABQuantity.Peek(tech->HeapID) && schedule(tech)) return true;
    for (auto* t:superSites) if (Wants(h,*t) && schedule(t)) break;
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
bool TryDefense(HouseClass& h,int type)
{
    if (h.Is_Human_Player() || !h.IsStarted || h.IsDefeated ||
        unsigned(type)>=unsigned(BuildingTypes.Count())) return false;
    const auto* part=BuildingTypes[type];
    if (!part || part->BuildCat!=5) return false;
    // A veto consumes this candidate even without a separate defense queue.
    // Returning false would let the caller issue the same BuildStructure order.
    const YR_BPlanV1 plan{-1,0,0,0,YR_TECHNO_BUILDING,type,1};
    if (!GameExtensions::Battle::Plan(YR_B_PRODUCTION,&h,plan,1,0,1)) return true;
    if (!Enabled() || part->IsWall || part->ToOverlay ||
        *part->PowersUpBuilding || GameExtensions::Units::Universal(part->Name()) ||
        GameExtensions::Site::Enabled(h,*part) || GameExtensions::Core::Limited(h,*part)) return false;
    if (h.Primary_ForDefenses || ProductionIndex::DefenseBusy(h)) return true;
    const int balance=h.Available_Money();
    if (!GameExtensions::B2::Choose(YR_B2_DEFENSE_FUNDS,h.HeapID,type,balance,0,balance>10) ||
        h.Can_Build(part,false,false)<=0) return false;
    // Use the native primary combat queue. The order, payment, refund and
    // producer references already participate in normal save and teardown.
    const auto result=h.Begin_Production(RTTI_BUILDINGTYPE,type,part->Naval,false);
    GameExtensions::Battle::Plan(YR_B_ORDER_RESULT,&h,plan,int(result),int(result),int(result));
    return result==PROD_OK;
}
void AdvanceDefense(HouseClass& h)
{
    auto* factory=h.Primary_ForDefenses;
    if (!factory || !Enabled() || h.Is_Human_Player()) return;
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
    auto* node=h.Base.Next_Buildable(type->HeapID);
    if (!node) { cancel(); return; }
    Cell cell=node->CellID;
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
    node=h.Base.Next_Buildable(type->HeapID);
    if (!node || h.Base.FailedToPlaceNode(node)>Rule->MaximumBuildingPlacementFailures) cancel();
}
}
