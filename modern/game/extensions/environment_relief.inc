// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Environment's anonymous namespace.
namespace Relief {
using Edit=YR_ReliefEditV1;
using Snapshot=YR_ReliefCellV1;
struct Region {
    std::vector<Edit> cells;
    int64_t wake=INT64_MAX;
    int32_t step{};
};
using IDs=std::set<int>;
struct Journal {
    std::map<int,Region> areas;
    std::map<int,int> owner;
    std::set<std::pair<int64_t,int>> wake;
};
Journal journal;
bool Timed() { return !journal.wake.empty(); }
bool DueNow() { return Timed() && journal.wake.begin()->first<=Frame; }
int Key(int x,int y) { return x+y*MAP_CELL_W; }
int Key(const Edit& v) { return Key(v.x,v.y); }
const YR_EnvironmentReliefV1* Planner() {
    auto* api=Policies::Tail<YR_EnvironmentReliefV1>(YR_ENVIRONMENT_SERVICE);
    return api && api->plan_relief ? api : nullptr;
}
bool Same(const Snapshot& a,const Snapshot& b) {
    return a.tile==b.tile && a.land==b.land && a.sub==b.sub && a.level==b.level &&
        a.slope==b.slope && a.elevation==b.elevation;
}
Snapshot State(const CellClass& c) {
    return {c.ITType==ISOTILE_NONE ? 65535 : int(c.ITType),int(c.Land),c.SubTile,
        uint8_t(c.Height),c.Ramp,uint8_t(c.Elevation)};
}
bool Free(const CellClass& c,const BuildingClass* carrier=nullptr) {
    return vacant(c,carrier) && !c.Cell_Bridge_Occupier() && !c.Jumpjet &&
        !c.Rubble && c.Overlay==OVERLAY_NONE && !c.IsUnderBridge && !c.IsBridgeDeck &&
        !c.BridgeDeckCell && !c.Has_Tunnel() && !c.IsAnimAttached &&
        c.Land!=LAND_WATER && c.Land!=LAND_TUNNEL && c.Ramp<=20;
}
struct Plan {
    std::vector<Edit> edits;
    bool anyLand{};
    const BuildingClass* carrier{};
    Snapshot shapes[21]{};
    uint32_t known{};
    static uint32_t __cdecl Read(void* context,int32_t x,int32_t y,Snapshot* out) noexcept {
        if (!out || unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return 0;
        const Cell id(x,y);
        if (!Map.In_Radar(id)) return 0;
        auto& c=Map[id];
        *out=State(c);
        if (!Free(c,static_cast<Plan*>(context)->carrier) || patches.contains(Key(x,y)) || out->level>14)
            return YR_RELIEF_READ|YR_RELIEF_BUSY;
        if (out->tile!=65535 && (unsigned(out->tile)>=unsigned(IsometricTileTypes.Count()) ||
            !IsometricTileTypes[out->tile])) return YR_RELIEF_READ|YR_RELIEF_BUSY;
        const bool movable=static_cast<Plan*>(context)->anyLand ||
            (c.Land==LAND_CLEAR && (out->tile==65535 || !out->tile || IsometricTileTypes[out->tile]->IsMorphable));
        return YR_RELIEF_READ|(movable ? YR_RELIEF_DEFORMABLE : 0);
    }
    static int32_t __cdecl Art(void* context,int32_t slope,int32_t level,Snapshot* out) noexcept {
        if (!out || unsigned(slope)>20 || unsigned(level)>14) return 0;
        auto& plan=*static_cast<Plan*>(context);
        // A slope's native art does not depend on altitude. Check the tile
        // and its single subimage only once per distinct slope in this edit.
        if (!(plan.known&(1u<<slope))) {
            const int base=int(IsometricTileTypeClass::RampStart);
            if (slope && (base<0 || base>=IsometricTileTypes.Count())) return 0;
            const int index=slope ? base+slope-1 : int(TILE_CLEAR);
            if (unsigned(index)>=unsigned(IsometricTileTypes.Count())) return 0;
            auto* tile=IsometricTileTypes[index];
            if (!tile || !tile->Is_Tile_Index_Valid(0,true) || tile->Land_Type(0)!=LAND_CLEAR ||
                tile->Ramp_Type(0)!=slope || (tile->Anim!=ANIM_NONE && !tile->AttachesTo)) return 0;
            int width{},height{};
            if (!tile->Get_Tile_Pixel_Dimensions(0,width,height)) return 0;
            const int elevation=(height-ISO_TILE_PIXEL_H)/(ISO_TILE_PIXEL_H/2);
            if (unsigned(elevation)>255) return 0;
            plan.shapes[slope]={index,int(LAND_CLEAR),0,0,uint8_t(slope),uint8_t(elevation)};
            plan.known|=1u<<slope;
        }
        *out=plan.shapes[slope];
        out->level=uint8_t(level);
        return 1;
    }
    static int32_t __cdecl Emit(void* context,const Edit* edit) noexcept {
        auto& plan=*static_cast<Plan*>(context);
        if (!edit || plan.edits.size()>=maxLayers || unsigned(edit->x)>=MAP_CELL_W ||
            unsigned(edit->y)>=MAP_CELL_H || edit->after.level>14 || edit->after.slope>20 ||
            unsigned(edit->after.tile)>65535) return 0;
        try { plan.edits.push_back(*edit); return 1; } catch (...) { return 0; }
    }
    int build(uint32_t mode,Cell center,int radius,int height,const Region* area=nullptr) {
        auto* service=Planner();
        if (!service) return YR_RELIEF_BLOCKED;
        YR_ReliefRequestV1 q{sizeof(q),mode,center.X,center.Y,radius,height,
            area ? area->cells.data() : nullptr,area ? uint32_t(area->cells.size()) : 0,
            this,Read,Art,Emit};
        return service->plan_relief(&q);
    }
};
void Remove(int id) {
    const auto it=journal.areas.find(id);
    if (it==journal.areas.end()) return;
    auto& area=it->second;
    journal.wake.erase({area.wake,id});
    for (auto& cell:area.cells) journal.owner.erase(Key(cell));
    journal.areas.erase(it);
}
void Enqueue(int id,int64_t wake) {
    auto& area=journal.areas.at(id);
    journal.wake.erase({area.wake,id});
    area.wake=wake;
    if (wake!=INT64_MAX) journal.wake.emplace(wake,id);
}
void Store(Journal& book,Region&& area) {
    if (area.cells.empty()) return;
    const int id=Key(area.cells.front());
    if (area.wake!=INT64_MAX) book.wake.emplace(area.wake,id);
    for (const auto& item:area.cells) book.owner.emplace(Key(item),id);
    book.areas.emplace(id,std::move(area));
}
bool Current(const Edit& v,const Snapshot& expected) {
    const Cell at(v.x,v.y);
    return Map.In_Radar(at) && Same(State(Map[at]),expected);
}
void Write(const Edit& e,const Snapshot& v) {
    auto& c=Map[Cell(e.x,e.y)];
    if (TacticalMap && (c.Height!=v.level || c.Ramp!=v.slope)) c.Register_As_Dirty();
    c.ITType=v.tile==65535 ? ISOTILE_NONE : IsometricTileType(v.tile);
    c.SubTile=v.sub;
    c.Height=char(v.level);
    c.Ramp=v.slope;
    c.Elevation=char(v.elevation);
}
bool SafeArt(const Snapshot& v) {
    if (v.tile==65535) return !v.slope && v.land==LAND_CLEAR;
    if (unsigned(v.tile)>=unsigned(IsometricTileTypes.Count())) return false;
    auto* t=IsometricTileTypes[v.tile];
    return t && t->Is_Tile_Index_Valid(v.sub,true) && t->Ramp_Type(v.sub)==v.slope &&
        t->Land_Type(v.sub)==v.land && (t->Anim==ANIM_NONE || t->AttachesTo!=v.sub);
}
// Plan and commit are synchronous on the game thread. Check the entire set
// before writing, install geometry together so adjacent LAT/height queries
// see the same image, and re-evaluate all passability once. Revert the whole
// batch on a native art mismatch. No live occupant or map pointer is saved.
int Commit(Plan& plan,const IDs& groups,int64_t wake,int step,Dirty& dirty) {
    std::map<int,Edit> merged;
    for (const int id:groups) {
        const auto& prior=journal.areas.at(id);
        for (const auto& e:prior.cells) {
            if (!Current(e,e.after)) { Remove(id); return YR_RELIEF_CONFLICT; }
            merged.emplace(Key(e),e);
        }
    }
    const size_t untouched=journal.owner.size()-merged.size();
    auto& edits=plan.edits;
    int last=-1;
    std::sort(edits.begin(),edits.end(),[](const auto& a,const auto& b) { return Key(a)<Key(b); });
    for (auto& e:edits) {
        const int key=Key(e);
        if (key==last || !Current(e,e.before)) return YR_RELIEF_CONFLICT;
        last=key;
        if (Same(e.before,e.after)) continue;
        const auto& c=Map[Cell(e.x,e.y)];
        if (!Free(c) || patches.contains(key) || !SafeArt(e.before) || !SafeArt(e.after))
            return YR_RELIEF_BLOCKED;
        auto [it,inserted]=merged.try_emplace(key,e);
        if (!inserted) it->second.after=e.after;
    }
    if (merged.size()+untouched>maxLayers) return YR_RELIEF_BLOCKED;
    Region next;
    next.wake=wake; next.step=step;
    next.cells.reserve(merged.size());
    for (const auto& e:edits) if (!Same(e.before,e.after)) Write(e,e.after);
    bool ok=true;
    for (const auto& e:edits) {
        if (Same(e.before,e.after)) continue;
        auto& c=Map[Cell(e.x,e.y)];
        dirty.mark(c);
        const auto actual=State(c);
        if (actual.level!=e.after.level || actual.slope!=e.after.slope ||
            actual.land!=e.after.land || actual.sub!=e.after.sub) ok=false;
        auto& entry=merged.at(Key(e));
        // Restoring the original geometry may select another native LAT
        // variant. It no longer belongs to this journal after restoration.
        entry.after=Same(entry.before,e.after) ? entry.before : actual;
    }
    if (!ok) {
        for (const auto& e:edits) if (!Same(e.before,e.after)) Write(e,e.before);
        for (const auto& e:edits) if (!Same(e.before,e.after)) dirty.mark(Map[Cell(e.x,e.y)]);
        return YR_RELIEF_BLOCKED;
    }
    for (const auto& [key,e]:merged) if (!Same(e.before,e.after)) next.cells.push_back(e);
    for (int id:groups) Remove(id);
    Store(journal,std::move(next));
    return YR_RELIEF_READY;
}
void Recover(int id,bool immediate,Dirty& dirty) {
    auto found=journal.areas.find(id);
    if (found==journal.areas.end()) return;
    auto& area=found->second;
    if (immediate) area.step=0;
    Plan plan;
    int result=YR_RELIEF_READY;
    if (area.step) result=plan.build(YR_RELIEF_STEP,Cell(0,0),0,1,&area);
    else {
        plan.edits.reserve(area.cells.size());
        for (const auto& v:area.cells) plan.edits.push_back({v.x,v.y,v.after,v.before});
    }
    if (result==YR_RELIEF_READY)
        result=Commit(plan,{id},int64_t(Frame)+(std::max)(1,area.step),area.step,dirty);
    if (result==YR_RELIEF_CONFLICT) Remove(id);
    else if (result!=YR_RELIEF_READY) Enqueue(id,int64_t(Frame)+30);
}
void Touch(IDs& ids,int x,int y) {
    if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return;
    auto found=journal.owner.find(Key(x,y));
    if (found!=journal.owner.end()) ids.insert(found->second);
}
void Apply(const Binding& b,Cell center,int range,Dirty& dirty) {
    const auto& kind=b.relief;
    IDs overlap;
    const int r=std::clamp(b.radius,0,16);
    const bool restore=b.restore && !b.top;
    const int reach=restore ? range : r;
    // Reverse membership costs one bounded disk per impact. Repeated hits
    // on a plateau refresh only the timed region actually touched.
    if (!journal.owner.empty()) {
        for (int y=-reach;y<=reach;++y) for (int x=-reach;x<=reach;++x)
            if (x*x+y*y<=reach*reach) Touch(overlap,center.X+x,center.Y+y);
    }
    if (restore) { for (int id:overlap) Recover(id,true,dirty); return; }
    if (!kind.mode || !b.duration) return;
    if (kind.mode==YR_SURFACE_FILL) {
        for (int id:overlap) {
            const auto& area=journal.areas.at(id);
            Plan plan;
            const int code=plan.build(kind.mode,center,r,kind.height,&area);
            if (code==YR_RELIEF_CONFLICT) Remove(id);
            else if (code==YR_RELIEF_READY) Commit(plan,{id},area.wake,area.step,dirty);
        }
        return;
    }
    const int64_t end=b.duration<0 ? INT64_MAX : int64_t(Frame)+b.duration;
    Plan plan;
    plan.anyLand=kind.affect_all_land!=0;
    const auto code=plan.build(kind.mode,center,r,kind.height);
    if (code==YR_RELIEF_EMPTY) {
        for (int id:overlap) {
            journal.areas.at(id).step=kind.restore_interval;
            Enqueue(id,end);
        }
        return;
    }
    if (code!=YR_RELIEF_READY || plan.edits.empty()) return;
    // Join touching edges and corners, preserving each cell's first snapshot.
    // No search across unrelated groups, even on a heavily modified map.
    if (!journal.owner.empty()) for (auto& v:plan.edits)
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) Touch(overlap,v.x+x,v.y+y);
    Commit(plan,overlap,end,kind.restore_interval,dirty);
}
void Due(Dirty& dirty) {
    while (!journal.wake.empty() && journal.wake.begin()->first<=Frame) {
        const int id=journal.wake.begin()->second;
        journal.wake.erase(journal.wake.begin());
        Recover(id,false,dirty);
    }
}
template<class Put> bool Save(Put& put) {
    if (!put(uint32_t(journal.areas.size()))) return false;
    for (auto& [id,area]:journal.areas) {
        if (!put(area.wake) || !put(area.step) || !put(uint32_t(area.cells.size()))) return false;
        for (const auto& v:area.cells) if (!put(v)) return false;
    }
    return true;
}
template<class Get> bool Load(Get& get,const std::map<int,Patch>& water) {
    uint32_t count{};
    if (!get(count) || count>maxLayers || (count && !Planner())) return false;
    Journal fresh;
    for (uint32_t i=0;i<count;++i) {
        Region area;
        uint32_t n{};
        if (!get(area.wake) || area.wake<0 || !get(area.step) || area.step<0 || !get(n) ||
            !n || n>maxLayers-fresh.owner.size()) return false;
        area.cells.resize(n);
        int last=-1;
        for (auto& e:area.cells) {
            if (!get(e) || unsigned(e.x)>=MAP_CELL_W || unsigned(e.y)>=MAP_CELL_H ||
                Key(e)<=last || fresh.owner.contains(Key(e)) || water.contains(Key(e))) return false;
            last=Key(e);
        }
        // Rebuild the derived indices exactly once after validating each saved
        // set of corners. Loading never writes unvalidated art to the map.
        Plan plan;
        if (plan.build(YR_RELIEF_VALIDATE,Cell(0,0),0,1,&area)!=YR_RELIEF_READY) return false;
        Store(fresh,std::move(area));
    }
    journal=std::move(fresh);
    return true;
}
}
