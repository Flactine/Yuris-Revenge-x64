// SPDX-License-Identifier: GPL-3.0-or-later
// Included by unit_spawn.cpp. A draft belongs to the local offline cursor.
// Only complete groups reach a building. Partial click history never enters
// simulation and is discarded on cancellation, reload or host destruction.
namespace {
void ClearDraft() { draft={}; planningHub=false; }
Plan* Manual(const BuildingTypeClass* type) {
    if (!type || plans.empty() || !RulesActive()) return nullptr;
    auto it=plans.find(type);
    if (it==plans.end() || it->second.data.kind!=YR_SPAWN_HUB ||
        !(it->second.data.flags&YR_HUB_MANUAL)) return nullptr;
    return Resolve(it->second);
}
void BeginHub(BuildingClass& host,const BuildingTypeClass& product,Cell origin,int pending) {
    draft={};
    draft.host=&host; draft.product=&product; draft.origin=origin; draft.pending=pending;
    draft.sites.source=product.Fetch_Heap_ID();
    planningHub=true;
}
Cell Site(unsigned i) { return draft.origin+Cell(draft.sites.x[i],draft.sites.y[i]); }
const BuildingTypeClass& Child(const Plan& plan,unsigned i) {
    return *static_cast<const BuildingTypeClass*>(plan.slots[i]);
}
bool CheckSlot(const Plan& plan,unsigned index,Cell cell) {
    const auto& child=Child(plan,index);
    auto* base=draft.host->Class;
    if (!base || child.IsWall || child.ToOverlay || child.PowersUpBuilding[0] ||
        !Map.In_Radar(cell) || Map[cell].Is_Shrouded() || !child.Legal_Placement(cell,PlayerPtr)) return false;
    const int dx=cell.X-draft.origin.X,dy=cell.Y-draft.origin.Y;
    if (std::abs(dx)>64 || std::abs(dy)>64) return false;
    const auto* layout=UpgradeWork::HubLayout(draft.product);
    const int r=layout && layout->radius[index] ? layout->radius[index] : plan.data.radius;
    const int x=2*dx+child.Width()-base->Width(),y=2*dy+child.Height(false)-base->Height(false);
    if (x*x+y*y>4*r*r) return false;
    auto overlap=[&](const BuildingTypeClass& other,Cell at) {
        if (cell.X+child.Width()<=at.X || at.X+other.Width()<=cell.X ||
            cell.Y+child.Height(true)<=at.Y || at.Y+other.Height(true)<=cell.Y) return false;
        // Consult actual irregular footprints only for intersecting boxes.
        for (auto* a=child.Occupy_List(true);a && *a!=REFRESH_EOL;++a)
            for (auto* b=other.Occupy_List(true);b && *b!=REFRESH_EOL;++b)
                if (cell+*a==at+*b) return true;
        return false;
    };
    if (overlap(*base,draft.origin)) return false;
    // Only the already staged local group (at most 63 other ghost slots)
    // can overlap without being visible to native Legal_Placement.
    for (unsigned i=0;i<index;++i) if (overlap(Child(plan,i),Site(i))) return false;
    return true;
}
}
bool HoldHubUpgrade(BuildingClass& host,const BuildingTypeClass& part) {
    if (host.House!=PlayerPtr || !host.House->Is_Human_Player() || !Manual(&part)) return false;
    if (auto i=hubSites.find(&host);i!=hubSites.end() && i->second.source==part.Fetch_Heap_ID()) return false;
    if (!planningHub && !Map.PendingObjectPtr) BeginHub(host,part,host.PositionCoord.As_Cell(),-1);
    return true;
}
void CancelHubUpgrade(BuildingClass& host) {
    if (draft.host==&host) ClearDraft();
    if (auto it=hubSites.find(&host);it!=hubSites.end() && it->second.source==host.PluginOrder.type &&
        host.SquadPlan<0 && host.Class && host.Class->Fetch_Heap_ID()!=it->second.source) hubSites.erase(it);
}
bool PlanHub(BuildingClass* pending,BuildingClass* base,const Cell& clicked,Cell& anchor,bool valid,bool& complete) {
    complete=false;
    if (planningHub && draft.pending>=0 && (!pending || draft.pending!=pending->Fetch_ID())) ClearDraft();
    if (!planningHub) {
        if (!pending || !valid || !PlayerPtr || pending->House!=PlayerPtr || !Manual(pending->Class)) return false;
        auto* host=pending;
        if (*pending->Class->PowersUpBuilding) {
            if (!base || base->House!=PlayerPtr || !base->Can_Upgrade(pending->Class,PlayerPtr)) return true;
            host=base;
            anchor=host->PositionCoord.As_Cell();
        } else if (!pending->Class->Legal_Placement(anchor,PlayerPtr)) return true;
        BeginHub(*host,*pending->Class,anchor,pending->Fetch_ID());
        return true;
    }
    if (draft.pending<0 && pending) return false;
    auto* plan=Manual(draft.product);
    if (!plan || !draft.host || draft.host->House!=PlayerPtr) { ClearDraft(); return true; }
    auto& sites=draft.sites;
    const unsigned i=sites.count;
    if (i>=plan->data.count || !CheckSlot(*plan,i,clicked)) return true;
    sites.x[i]=short(clicked.X-draft.origin.X); sites.y[i]=short(clicked.Y-draft.origin.Y);
    if (++sites.count<plan->data.count) return true;
    // Recheck staged plots once on final click. If a unit has moved onto
    // one of them, roll the cursor back to that specific slot.
    for (unsigned j=0;j<i;++j) if (!CheckSlot(*plan,j,Site(j))) { sites.count=j; return true; }
    if (draft.pending>=0 && draft.host->Class==draft.product &&
        !draft.product->Legal_Placement(draft.origin,PlayerPtr)) {
        ClearDraft();
        return true;
    }
    sites.first=~0ull>>(64-sites.count);
    if (draft.pending<0) { CommitHub(true); return true; }
    complete=true;
    anchor=draft.origin;
    return false;
}
void CommitHub(bool queued) {
    if (!planningHub) return;
    if (queued && draft.host) hubSites.insert_or_assign(draft.host,draft.sites);
    ClearDraft();
}
bool UndoHub(bool all) {
    if (!planningHub) return false;
    if (!all && draft.sites.count) { --draft.sites.count; return true; }
    auto* cancel=draft.pending<0 ? draft.host : nullptr;
    ClearDraft();
    if (cancel) UpgradeWork::Cancel(*cancel,true);
    return true;
}
void PreviewHub(const Cell& cursor,HubPreview show) {
    if (!planningHub || !show) return;
    if (!draft.host || draft.host->House!=PlayerPtr ||
        (draft.pending>=0 && (!Map.PendingObjectPtr || Map.PendingObjectPtr->Fetch_ID()!=draft.pending))) {
        ClearDraft();
        return;
    }
    auto* plan=Manual(draft.product);
    if (!plan) return;
    if (draft.host->Class==draft.product) show(*draft.product,draft.origin,true);
    // Each staged ghost and the single pointer candidate needs one draw.
    for (unsigned i=0;i<draft.sites.count;++i) show(Child(*plan,i),Site(i),true);
    const unsigned i=draft.sites.count;
    if (i<plan->data.count) show(Child(*plan,i),cursor,CheckSlot(*plan,i,cursor));
}
