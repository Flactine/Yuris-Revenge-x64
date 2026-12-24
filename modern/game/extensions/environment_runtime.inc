// SPDX-License-Identifier: GPL-3.0-or-later
#include "environment_runtime.h"
#include "environment_binding.h"
#include "optional_policies.h"
#include "game/common_object.h"
#include "cone_geometry.h"
#include "terrain_layers.h"
#include "unit_runtime.h"
#include "isotype.h"
#include "techtype.h"
#include "building.h"
#include "builtype.h"
#include "unit.h"
#include "unittype.h"
#include "rules.h"
#include "inline.h"
#include "dsurface.h"
#include "zbuffer.h"
#include "_alpha.h"
#include "_surface.h"
#include "_tactica.h"
#include "_rect.h"
#include "tactical.h"
#include "color.hh"
#include "lightstorm.h"
#include <map>
#include <set>
#include <cmath>
void __fastcall FUN_0053AD00(int,int,int,bool);
void __fastcall FUN_0053C280(void);
namespace GameExtensions::Environment {
namespace {
struct Binding : YR_EnvBindingV1 {
    char profile[128]{};
    int32_t top{};
    YR_SurfaceLimitsV1 relief{};
};
struct Ground { int32_t x,y,tile,sub,level,elevation,applied,appliedSub; };
struct Patch : Ground { Layers layers; uint8_t thaw{}; };
constexpr size_t maxLayers=131072;
size_t layerCount{};
struct Light { YR_EnvLightV1 profile; int64_t start,end; int32_t follow; uint64_t id{}; };
uint64_t nextLight=1;
std::map<int,Patch> patches;
WaterLinks waterLinks[2];
std::set<std::pair<int64_t,int>> expiry;
std::vector<Light> lights;
std::map<std::string,Binding,std::less<>> bindings,lamps;
std::map<std::string,int,std::less<>> surfaces;
std::set<std::string,std::less<>> foundations,platforms;
std::map<std::string,YR_SurfaceLimitsV1,std::less<>> ice;
int surface(const char* profile) {
    const auto it=surfaces.find(profile);
    if (it==surfaces.end()) return int(TILE_CLEAR);
    return DeckTile(it->second,IsometricTileTypes.Count(),int(TILE_CLEAR),[](int tile) {
        auto* t=IsometricTileTypes[tile];
        return t && t->Is_Tile_Index_Valid(0,false) && !t->Ramp_Type(0) &&
            (t->Land_Type(0)==LAND_CLEAR || t->Land_Type(0)==LAND_ICE);
    });
}
int tileFor(const Layers::Layer& layer) {
    const int normal=surface(layer.name);
    if (!layer.cracked) return normal;
    auto rule=ice.find(layer.name);
    if (rule==ice.end()) return normal;
    const int tile=rule->second.cracked_tile;
    if (tile<=0 || tile>=IsometricTileTypes.Count()) return normal;
    auto* t=IsometricTileTypes[tile];
    if (!t || !t->Is_Tile_Index_Valid(0,false) || t->Ramp_Type(0)) return normal;
    const auto land=normal==int(TILE_CLEAR) ? LAND_CLEAR : IsometricTileTypes[normal]->Land_Type(0);
    return t->Land_Type(0)==land ? tile : normal;
}
int64_t due=INT64_MAX;
bool enabled{},tinted{};
int nativeMask{},color[3]{};
int nativeActive() {
    return int(LightningStorm::Active || LightningStorm::Deferment>0) |
        (int(PsyDom::Status!=0 && PsyDom::Status!=5)<<1);
}
const auto* api() {
    const auto* p=Lookup<YR_EnvironmentV1>(YR_ENVIRONMENT_SERVICE,1);
    return p && p->begin && p->bind && p->mix && p->trace ? p : nullptr;
}
namespace Relief { bool Timed(); }
void schedule() { scheduled=!expiry.empty() || !lights.empty() || tinted || Relief::Timed(); }
uint64_t __cdecl StartLight(const YR_EnvLightV1* profile) noexcept {
    if (!enabled || !RulesActive() || !profile || !nextLight || lights.size()>=1024 ||
        !profile->duration || profile->duration< -1 || profile->delay<0 ||
        !*profile->group || !memchr(profile->group,0,sizeof profile->group)) return 0;
    for (auto value:profile->color) if (unsigned(value)>2000) return 0;
    const int64_t start=int64_t(Frame)+profile->delay;
    try {
        lights.push_back({*profile,start,profile->duration<0 ? INT64_MAX : start+profile->duration,0,nextLight});
    } catch (...) { return 0; }
    due=(std::min)(due,start);
    scheduled=true;
    return nextLight++;
}
int32_t __cdecl StopLight(uint64_t handle) noexcept {
    if (!enabled || !RulesActive() || !handle) return 0;
    // External cancellation alone searches the bounded list. Stable removal
    // preserves mixing order and avoids a second index on every expiration.
    auto it=std::find_if(lights.begin(),lights.end(),[handle](const auto& x){return x.id==handle;});
    if (it==lights.end()) return 0;
    lights.erase(it);
    due=Frame;
    schedule();
    return 1;
}
void mix() {
    const auto* p=api();
    if (!p || !Scen) return;
    due=INT64_MAX;
    std::vector<YR_EnvLightV1> active;
    // Only transitions and load visit the bounded effect list. Unchanged
    // frames check the next deadline without allocating or mixing.
    const int current=nativeActive();
    nativeMask=0;
    std::erase_if(lights,[current,&active](const Light& l) {
        const auto phase=Phase(Frame,l.start,l.end,l.follow,current);
        if (phase.finished) return true;
        nativeMask|=l.follow;
        due=(std::min)(due,phase.wake);
        if (phase.active) active.push_back(l.profile);
        return false;
    });
    const auto& base=Scen->NormalLighting;
    int input[]={base.RedTint*10,base.GreenTint*10,base.BlueTint*10,1000},out[4]{};
    if (!active.empty() && p->mix(active.data(),uint32_t(active.size()),input,out)) {
        for (int i=0;i<3;++i) color[i]=out[i]*out[3]/1000;
        tinted=true;
        // Rules may already be attached before a map exists (headless host
        // or loading). Keep the logical color without touching native drawers.
        if (TacticalMap && Map.Array.Length()) FUN_0053AD00(color[0],color[1],color[2],true);
    } else if (tinted) {
        tinted=false;
        if (TacticalMap && Map.Array.Length()) FUN_0053C280(); // Reapply any still-active storm, dominator or flash.
    }
}
bool vacant(const CellClass& c,const BuildingClass* site) {
    const auto* obj=c.Cell_Occupier();
    if (!site || obj!=site) return !c.OccupiedBy && !obj;
    const unsigned owner=unsigned(site->House->HeapID);
    return !obj->Next && owner<32 && !(c.OccupiedBy & ~(1u<<owner));
}
bool clearCell(const CellClass& c,const BuildingClass* site=nullptr) {
    return vacant(c,site) && !c.Cell_Bridge_Occupier() &&
        c.Overlay==OVERLAY_NONE && !c.IsUnderBridge && !c.IsBridgeDeck && !c.Rubble &&
        ((!c.Flag.Occupy.Building && !c.Flag.Occupy.Monolith) || (site && c.Cell_Occupier()==site)) &&
        !c.Has_Tunnel() && !c.Ramp;
}
struct Dirty {
    DynamicVectorClass<Cell> cells;
    std::vector<Cell> melted;
    void mark(CellClass& c) {
        if (!cells.Count()) cells.Set_Growth_Step(128);
        cells.Add(c.CellID);
        c.Recalc_Attributes();
        Map.Radar_Cell(c.CellID);
        if (TacticalMap) c.Register_As_Dirty();
    }
    void apply() {
        if (!cells.Count()) return;
        // Like a destroyed bridge, one water crossing may join disconnected
        // zones. Rebuild native connectivity once for this batch, then repair
        // only the touched subzones and invalidate their minimap colors.
        Map.Zone_Reset();
        Map.Recalc_Cells_In_List(cells);
        Map.Redraw_Radar(false);
        Map.Flag_To_Redraw(GS_REDRAW_ALL);
        // Only cells actually converted to water can strand occupants.
        // Commit topology before damage, which may trigger another impact.
        std::vector<YR::Common::TechnoRef> affected;
        for (Cell id:melted) {
            auto& c=Map[id];
            if (c.Land_Type()!=LAND_WATER) continue;
            // A casualty can kill or move the next occupant. Snapshot only
            // this thawed cell and resolve each identity again before damage.
            affected.clear();
            for (auto* o=c.Cell_Occupier();o;o=o->Next)
                if (o->Fetch_RTTI()==RTTI_UNIT || o->Fetch_RTTI()==RTTI_INFANTRY)
                    affected.push_back(YR::Common::Reference(*static_cast<TechnoClass*>(o)));
            for (auto ref:affected) {
                auto* u=const_cast<TechnoClass*>(YR::Common::Resolve(ref).object);
                if (!u || u->Strength<=0 || u->IsOnBridge || u->IsInLimbo || u->IsSinking ||
                    u->Get_Cell()!=id || c.Land_Type()!=LAND_WATER) continue;
                const auto* t=u->Techno_Type_Class();
                if (!t || t->JumpJet || unsigned(t->Speed)>=SPEED_COUNT ||
                    ::Ground[LAND_WATER].Cost[t->Speed]!=0) continue;
                if (ref.kind==RTTI_UNIT) {
                    u->IsSinking=true;
                    u->Stun();
                } else {
                    int damage=u->Strength;
                    u->Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,true);
                }
            }
        }
    }
};
#include "environment_relief.inc"
bool ours(const CellClass& c,const Ground& a) {
    return c.ITType==a.applied && c.SubTile==a.appliedSub &&
        c.Height==a.level && c.Elevation==a.elevation && !c.Ramp;
}
bool platform(const CellClass& c,const Patch& a) {
    if (a.layers.stack.empty() || !platforms.contains(a.layers.stack.back().name) ||
        c.Height!=a.level || c.Elevation!=a.elevation || c.Ramp || c.SubTile!=a.appliedSub ||
        c.IsUnderBridge || c.IsBridgeDeck || c.Has_Tunnel()) return false;
    const auto valid=[](int tile,int sub) {
        return unsigned(tile)<unsigned(IsometricTileTypes.Count()) && IsometricTileTypes[tile] &&
            IsometricTileTypes[tile]->Is_Tile_Index_Valid(sub,false) && !IsometricTileTypes[tile]->Ramp_Type(sub);
    };
    if (!valid(a.applied,a.appliedSub) || !valid(int(c.ITType),c.SubTile)) return false;
    const auto expected=IsometricTileTypes[a.applied]->Land_Type(a.appliedSub);
    return c.Land_Type()==expected && IsometricTileTypes[c.ITType]->Land_Type(c.SubTile)==expected;
}
void change(int key,Cell id,const Binding* place,int damage,bool top,bool restore,Dirty& dirty) {
    auto it=patches.find(key);
    if (place || it!=patches.end()) InvalidateWater();
    if (!Map.In_Radar(id)) {
        if (it!=patches.end()) {
            expiry.erase({it->second.layers.wake,key});
            layerCount-=it->second.layers.stack.size();
            patches.erase(it);
        }
        return;
    }
    auto& c=Map[id];
    const bool fresh=it==patches.end();
    if (fresh) {
        if (!place || c.Land!=LAND_WATER || c.ITType<0 || !clearCell(c) || layerCount>=maxLayers) return;
        it=patches.try_emplace(key).first;
        static_cast<Ground&>(it->second)={id.X,id.Y,int(c.ITType),c.SubTile,c.Height,c.Elevation,0,0};
    }
    auto& a=it->second;
    auto& layers=a.layers;
    if (!fresh) {
        expiry.erase({layers.wake,key});
        layerCount-=layers.stack.size();
        // Foreign map edits take precedence; never overwrite their geometry.
        if (!ours(c,a) && !platform(c,a)) { patches.erase(it); return; }
        // Adopt same-surface platform art before any layer disappears, so a
        // fixed occupant's saved recovery still identifies the visible tile.
        a.applied=int(c.ITType); a.appliedSub=c.SubTile;
        if (!layers.stack.empty()) {
            const auto& current=layers.stack.back();
            // Like cracked ice, an expiring or destroyed platform can drop
            // mobile occupants into water. Land fill waits for them to leave.
            a.thaw=current.ice || platforms.contains(current.name);
        }
        layers.Expire(Frame);
        if (damage>0 || top || restore) layers.Damage(damage,top,restore);
    }
    if (place && clearCell(c)) {
        Layers::Layer layer{};
        strcpy_s(layer.name,place->profile);
        layer.hp=place->strength;
        layer.ice=uint8_t(ice.contains(layer.name));
        layer.end=place->duration<0 ? Layers::never : int64_t(Frame)+place->duration;
        layers.Put(layer,layerCount+layers.stack.size()<maxLayers);
    }
    if (!layers.stack.empty()) {
        a.thaw=0;
        const int tile=tileFor(layers.stack.back());
        if (fresh || (tile!=int(c.ITType) && clearCell(c))) {
            c.ITType=IsometricTileType(tile);
            c.SubTile=0;
            dirty.mark(c);
            a.applied=int(c.ITType);
            a.appliedSub=c.SubTile;
        }
        layerCount+=layers.stack.size();
    } else {
        if (fresh) { patches.erase(it); return; }
        bool mobileOnly=a.thaw && !c.Cell_Building() && !c.Cell_Bridge_Occupier() &&
            c.Overlay==OVERLAY_NONE && !c.IsUnderBridge && !c.IsBridgeDeck && !c.Rubble &&
            !c.Flag.Occupy.Building && !c.Flag.Occupy.Monolith && !c.Has_Tunnel() && !c.Ramp;
        if (mobileOnly) {
            // Only this recovering cell's content is visited at expiry or a
            // 30-frame retry; native occupancy flags cannot classify objects.
            for (auto* o=c.Cell_Occupier();o;o=o->Next)
                if (!o->Is_Foot()) { mobileOnly=false; break; }
        }
        if (!mobileOnly && !clearCell(c)) layers.Retry(Frame);
        else {
            const bool valid=unsigned(a.tile)<unsigned(IsometricTileTypes.Count()) && IsometricTileTypes[a.tile] &&
                IsometricTileTypes[a.tile]->Is_Tile_Index_Valid(a.sub,true) &&
                IsometricTileTypes[a.tile]->Land_Type(a.sub)==LAND_WATER;
            if (valid) {
                c.ITType=IsometricTileType(a.tile);
                c.SubTile=static_cast<unsigned char>(a.sub);
                dirty.mark(c);
                if (mobileOnly) dirty.melted.push_back(id);
            }
            patches.erase(it);
            return;
        }
    }
    if (layers.wake!=Layers::never) expiry.emplace(layers.wake,key);
}
}
void Begin(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,YR_ListEntriesV1 keys) {
    InvalidateWater();
    foundations.clear(); platforms.clear(); paving=false;
    ice.clear(); iceEnabled=false;
    bindings.clear(); lamps.clear(); surfaces.clear(); cones=bound=false;
    const auto* p=api();
    enabled=p && p->begin(&cfg,has,keys);
    if (auto* ext=Policies::Tail<YR_EnvironmentLightingV1>(YR_ENVIRONMENT_SERVICE);
        enabled && ext && ext->attach && ext->begin_light && ext->end_light)
        ext->attach(StartLight,StopLight);
}
void Bind(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* name,bool unit) {
    if (!enabled || !name) return;
    // The provider may derive a binding without a literal per-type key.
    // Share the existing rules pass; never probe configuration during draw.
    Binding value{};
    if (const auto* p=api(); ReadBinding(p,cfg,has,name,unit,value)) {
        if (!unit && (value.duration || value.restore)) {
            const auto* extra=p->struct_size>=sizeof(YR_EnvironmentLayersV1) ?
                reinterpret_cast<const YR_EnvironmentLayersV1*>(p) : nullptr;
            if (extra && extra->profile) {
                if (!extra->profile(&cfg,has,name,value.profile,sizeof value.profile,&value.top) ||
                    !value.profile[0] || !memchr(value.profile,0,sizeof value.profile)) value.duration=0;
            } else strcpy_s(value.profile,"Default");
            if (value.duration && p->struct_size>=sizeof(YR_EnvironmentTileV1)) {
                const auto* ext=reinterpret_cast<const YR_EnvironmentTileV1*>(p);
                YR_SurfaceLimitsV1 limits{};
                const bool limited=Policies::SurfaceLimits(cfg,has,value.profile,limits);
                if (limited && limits.mode>=YR_SURFACE_RAISE) {
                    if (Relief::Planner() && limits.height>=1 && limits.height<=4 && limits.restore_interval>=0)
                        value.relief=limits;
                    else value.duration=0;
                } else if (value.strength<0) value.duration=0;
                else if (limited && (limits.mode==YR_SURFACE_PLATFORM || limits.mode==YR_SURFACE_ICE)) {
                    surfaces.insert_or_assign(value.profile,limits.tile);
                    if (limits.mode==YR_SURFACE_PLATFORM) platforms.emplace(value.profile);
                    if (limits.mode==YR_SURFACE_ICE) {
                        ice.insert_or_assign(value.profile,limits);
                        iceEnabled=true;
                    }
                } else if (ext->tile) surfaces.insert_or_assign(value.profile,ext->tile(&cfg,has,value.profile));
            }
        }
        (unit ? lamps : bindings).insert_or_assign(name,value);
        (unit ? cones : bound)=true;
    }
}
void Clear() {
    for (auto& links:waterLinks) links.Reset();
    Relief::journal={};
    if (auto* ext=Policies::Tail<YR_EnvironmentLightingV1>(YR_ENVIRONMENT_SERVICE); ext && ext->attach)
        ext->attach(nullptr,nullptr);
    nextLight=1;
    foundations.clear(); platforms.clear(); paving=false;
    iceEnabled=false; ice.clear();
    enabled=bound=cones=scheduled=tinted=false;
    nativeMask=0;
    layerCount=0;
    surfaces.clear();
    bindings.clear(); lamps.clear(); expiry.clear(); patches.clear(); lights.clear(); due=INT64_MAX;
    if (auto* p=api()) p->begin(nullptr,nullptr,nullptr);
}
void BindFoundation(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* id) {
    if (!enabled || !id) return;
    Bind(cfg,has,id);
    const auto it=bindings.find(id);
    if (it!=bindings.end() && it->second.duration && it->second.profile[0]) {
        foundations.emplace(id);
        paving=true;
    }
}
// Check the same footprint that Impact will visit, ignoring only the
// construction carrier. Never consume a completed structure for a no-op.
bool CanPave(const Binding& b,Cell center,const BuildingClass& site) {
    const int r=std::clamp(b.radius,0,16);
    if (b.relief.mode) {
        Relief::Plan plan;
        plan.carrier=&site;
        plan.anyLand=b.relief.affect_all_land!=0;
        if (b.relief.mode==YR_SURFACE_FILL) {
            Relief::IDs overlap;
            for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x)
                if (x*x+y*y<=r*r) Relief::Touch(overlap,center.X+x,center.Y+y);
            for (int id:overlap) {
                plan.edits.clear();
                const auto& area=Relief::journal.areas.at(id);
                if (plan.build(b.relief.mode,center,r,b.relief.height,&area)==YR_RELIEF_READY && !plan.edits.empty()) return true;
            }
            return false;
        }
        return plan.build(b.relief.mode,center,r,b.relief.height)==YR_RELIEF_READY && !plan.edits.empty();
    }
    if (b.strength<=0) return false;
    for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
        if (x*x+y*y>r*r) continue;
        const Cell id(center.X+x,center.Y+y);
        if (!Map.In_Radar(id)) continue;
        const auto& c=Map[id];
        if (!clearCell(c,&site)) continue;
        const auto pos=patches.find(id.X+MAP_CELL_W*id.Y);
        if (pos==patches.end()) {
            if (c.Land==LAND_WATER && c.ITType>=0 && layerCount<maxLayers) return true;
        } else if (ours(c,pos->second) || platform(c,pos->second)) {
            const auto& stack=pos->second.layers.stack;
            if (stack.size()<Layers::limit && layerCount<maxLayers) return true;
            for (const auto& layer:stack) if (!strcmp(layer.name,b.profile)) return true;
        }
    }
    return false;
}
bool Pave(BuildingClass& site) {
    if (!paving || !site.ActuallyPlacedOnMap || site.CurrentMission==MISSION_CONSTRUCTION ||
        site.MissionQueue==MISSION_CONSTRUCTION || site.CurrentMission==MISSION_DECONSTRUCTION ||
        site.MissionQueue==MISSION_DECONSTRUCTION || !RulesActive() || !api() ||
        !site.House || !foundations.contains(site.Class->Name()) || !PaveDue(site.PaveRetry)) return false;
    const auto where=site.Center_Coord();
    const auto* name=site.Class->Name();
    const auto binding=bindings.find(name);
    if (binding==bindings.end() || !Map.In_Radar(where.As_Cell()) || !CanPave(binding->second,where.As_Cell(),site)) return false;
    if (!site.Limbo()) { site.PaveRetry=30; return false; }
    // Release the occupied foundation before applying the normal terrain
    // placement checks. The type and its INI name outlive this instance.
    site.Delete_Me();
    Impact(where,name,-1,0,0);
    return true;
}
void EnterIce(const UnitClass& unit) {
    if (!RulesActive() || patches.empty() || !unit.Class || unit.IsSinking || unit.Class->JumpJet ||
        unit.IsOnBridge || unit.IsInLimbo || unit.Get_Height_AGL()>0) return;
    const Cell id=unit.Get_Cell();
    const int key=id.X+id.Y*MAP_CELL_W;
    auto it=patches.find(key);
    if (it==patches.end() || it->second.layers.stack.empty()) return;
    auto& patch=it->second;
    auto& layers=patch.layers;
    auto& c=Map[id];
    if (!layers.stack.back().ice || !ours(c,patch)) return;
    const auto p=ice.find(layers.stack.back().name);
    if (p==ice.end()) return;
    const auto& limits=p->second;
    const auto before=layers.wake;
    if (!layers.LoadIce(unit.Class->Weight,limits.crack_weight,limits.break_weight,limits.crack_delay,Frame)) return;
    expiry.erase({before,key});
    expiry.emplace(layers.wake,key);
    schedule();
    // Immediate break still drains at the terrain tick, outside locomotion.
    const auto tile=tileFor(layers.stack.back());
    if (tile!=int(c.ITType)) {
        c.ITType=IsometricTileType(tile);
        c.SubTile=0;
        patch.applied=tile; patch.appliedSub=0;
        c.Recalc_Attributes();
        Map.Radar_Cell(id);
        if (TacticalMap) c.Register_As_Dirty();
    }
}
bool IsPlatform(const CellClass& cell) {
    if (!enabled || !RulesActive() || patches.empty()) return false;
    const auto id=cell.CellID;
    const auto it=patches.find(id.X+id.Y*MAP_CELL_W);
    return it!=patches.end() && platform(cell,it->second);
}
void InvalidateWater() {
    for (auto& links:waterLinks) links.Invalidate();
}
bool PlatformRoute(const FootClass& mover,const Cell& from,const Cell& to,int zone) {
    if (patches.empty() || platforms.empty() || (zone!=MZONE_WATER && zone!=MZONE_WATER_BEACH) ||
        mover.Fetch_RTTI()!=RTTI_UNIT || mover.IsOnBridge || !enabled || !RulesActive()) return false;
    const auto& boat=static_cast<const UnitClass&>(mover);
    if (boat.DiveDepth<=0 || !boat.Class || !boat.Class->Underwater || boat.IsSinking) return false;
    const auto* traits=Units::Traits(boat.Class->Name());
    if (!traits || !(traits->flags&YR_DIVE_ENABLE) || (traits->flags&YR_DIVE_NO_BRIDGE)) return false;
    auto node=[&](Cell id) {
        if (!Map.In_Local_Radar(id) || !Map.In_Radar(id)) return 0;
        const auto& c=Map[id];
        if (c.Land_Type()==LAND_WATER || (zone==MZONE_WATER_BEACH && c.Land_Type()==LAND_BEACH))
            return WaterLinks::Zone(Map.Get_Cell_Zone(&id,MZoneType(zone),false));
        return IsPlatform(c) ? WaterLinks::Deck(id.X+MAP_CELL_W*id.Y) : 0;
    };
    const int start=node(from),end=node(to);
    if (!start || !end || start==end) return false;
    auto& links=waterLinks[zone==MZONE_WATER_BEACH];
    if (!links.ready) {
        // Only materialized terrain patches and their eight neighbors, once
        // on first cross-zone request after topology or layer changes.
        links.Reset();
        for (const auto& [key,p]:patches) {
            const Cell id(p.x,p.y);
            if (!Map.In_Local_Radar(id) || !Map.In_Radar(id) || !platform(Map[id],p)) continue;
            for (int i=0;i<8;++i)
                links.Join(WaterLinks::Deck(key),node(::Adjacent_Cell(id,FacingType(i))));
        }
        links.ready=true;
    }
    return links.Cross(start,end);
}
bool UnderPlatform(const UnitClass& unit,const CellClass& cell) {
    if (!unit.Class || !unit.Class->Underwater || unit.DiveDepth<=0 || unit.IsOnBridge) return false;
    const auto* traits=Units::Traits(unit.Class->Name());
    return traits && PlatformPassage(IsPlatform(cell),(traits->flags&YR_DIVE_ENABLE)!=0,
        unit.DiveDepth>0,(traits->flags&YR_DIVE_NO_BRIDGE)==0,unit.IsOnBridge);
}
void Tick() {
    if (!scheduled || !RulesActive()) return;
    if ((!expiry.empty() && expiry.begin()->first<=Frame) || Relief::DueNow()) {
        Dirty dirty;
        Relief::Due(dirty);
        while (!expiry.empty() && expiry.begin()->first<=Frame) {
            const int key=expiry.begin()->second;
            expiry.erase(expiry.begin());
            change(key,Cell(key%MAP_CELL_W,key/MAP_CELL_W),nullptr,0,false,false,dirty);
        }
        dirty.apply();
    }
    if (due<=Frame || (nativeMask && (nativeMask&~nativeActive()))) mix();
    schedule();
}
void OverrideTint(int& r,int& g,int& b,bool& tint) {
    if (!tinted || !RulesActive() || (!tint && r>=0)) return;
    r=color[0]; g=color[1]; b=color[2]; tint=true;
}
static const Binding* effect(const char* id,int kind) {
    if (!id) return nullptr;
    auto it=bindings.find(id);
    if (it==bindings.end()) return nullptr;
    const auto& b=it->second;
    int follow=0,delay=b.light.delay,duration=b.light.duration;
    if (duration==-2) {
        if (kind==SUPER_LIGHTNING_STORM) {
            follow=1;
            duration=LightningStorm::Duration;
            delay=(std::max)(0,LightningStorm::Deferment);
        } else if (kind==SUPER_PSYCHIC_DOMINATOR) {
            follow=2;
            duration=-1;
        } else duration=0;
    }
    if ((duration>0 || (kind>=0 && duration==-1)) && lights.size()<1024 && (!follow || (follow&nativeActive()))) {
        const int64_t start=int64_t(Frame)+delay;
        lights.push_back({b.light,start,duration<0 ? INT64_MAX : start+duration,follow});
        nativeMask|=follow;
        due=(std::min)(due,start);
        scheduled=true;
    }
    return &b;
}
void Fired(const char* weapon) {
    if (RulesActive() && api()) effect(weapon,-1);
}
void Impact(const Coord& at,const char* name,int kind,int damage,int spread) {
    if (!RulesActive() || !name || !api()) return;
    const auto* b=effect(name,kind);
    const auto center=at.As_Cell();
    const int range=std::clamp(spread,0,16);
    const int radius=b && b->duration && !b->relief.mode ? std::clamp(b->radius,0,16) : -1;
    if (!Map.In_Radar(center)) return;
    Dirty dirty;
    if (b && (b->relief.mode || (b->restore && !b->top && !Relief::journal.owner.empty())))
        Relief::Apply(*b,center,range,dirty);
    if (radius>=0 || !patches.empty()) {
        const int span=(std::max)(range,radius);
        const int amount=(std::max)(0,b && b->damage>=0 ? b->damage : damage);
        // A bounded disk at impact only. Every affected cell can have its
        // own water tile, occupancy, health and expiry.
        for (int y=-span;y<=span;++y) for (int x=-span;x<=span;++x) {
            const int d=x*x+y*y;
            if (d>span*span) continue;
            Cell id(center.X+x,center.Y+y);
            if (!Map.In_Radar(id)) continue;
            const bool hit=d<=range*range;
            const auto* place=radius>=0 && d<=radius*radius ? b : nullptr;
            if (!place && (!hit || (!amount && !(b && b->restore)))) continue;
            change(id.X+MAP_CELL_W*id.Y,id,place,hit ? amount : 0,hit && b && b->top,
                hit && b && b->restore && !b->top,dirty);
        }
    }
    dirty.apply();
    schedule();
}
long Save(IStream* s) {
    auto put=[&](const auto& v){ULONG n{};return s && s->Write(&v,sizeof v,&n)==S_OK && n==sizeof v;};
    if (!put(uint32_t(patches.size())) || !put(uint32_t(lights.size())) || !put(nextLight)) return STG_E_WRITEFAULT;
    // Save each materialized change once. No native or DLL pointers.
    for (const auto& [key,a]:patches) {
        if (!put(static_cast<const Ground&>(a)) || !put(a.thaw) || !put(a.layers.wake) ||
            !put(uint32_t(a.layers.stack.size()))) return STG_E_WRITEFAULT;
        for (const auto& layer:a.layers.stack)
            if (!put(layer.name) || !put(layer.hp) || !put(layer.end) || !put(layer.ice) || !put(layer.cracked)) return STG_E_WRITEFAULT;
    }
    for (const auto& l:lights)
        if (!put(l.profile) || !put(l.start) || !put(l.end) || !put(l.follow) || !put(l.id))
            return STG_E_WRITEFAULT;
    return Relief::Save(put) ? S_OK : STG_E_WRITEFAULT;
}
long Load(IStream* s) {
    Relief::journal={};
    auto get=[&](auto& v){ULONG n{};return s && s->Read(&v,sizeof v,&n)==S_OK && n==sizeof v;};
    InvalidateWater();
    patches.clear(); expiry.clear(); lights.clear(); scheduled=tinted=false; nativeMask=0; layerCount=0; due=INT64_MAX;
    uint32_t cells{},count{};
    nextLight=1;
    uint64_t next{},previous{};
    if (!get(cells) || cells>MAP_CELL_W*MAP_CELL_H || !get(count) || count>1024 || !get(next) || ((cells||count) && !api()))
        return STG_E_INVALIDHEADER;
    try {
        decltype(patches) temp;
        decltype(expiry) timers;
        decltype(lights) pending(count);
        size_t total{};
        for (uint32_t i=0;i<cells;++i) {
            Patch a{};
            uint32_t n{};
            if (!get(static_cast<Ground&>(a)) || unsigned(a.x)>=MAP_CELL_W || unsigned(a.y)>=MAP_CELL_H ||
                unsigned(a.sub)>255 || unsigned(a.appliedSub)>255 || unsigned(a.level)>14 ||
                unsigned(a.tile)>=65535u || (a.applied!=int(ISOTILE_NONE) && unsigned(a.applied)>=65535u) ||
                !get(a.thaw) || a.thaw>1 || !get(a.layers.wake) || !get(n) || (n && a.thaw) ||
                n>Layers::limit || n>maxLayers-total) return STG_E_INVALIDHEADER;
            total+=n;
            a.layers.stack.resize(n);
            for (auto& layer:a.layers.stack)
                if (!get(layer.name) || !get(layer.hp) || !get(layer.end) || !get(layer.ice) || !get(layer.cracked))
                    return STG_E_INVALIDHEADER;
            if (!a.layers.ValidState()) return STG_E_INVALIDHEADER;
            const auto key=a.x+MAP_CELL_W*a.y;
            if (a.layers.wake!=Layers::never) timers.emplace(a.layers.wake,key);
            if (!temp.emplace(key,std::move(a)).second) return STG_E_INVALIDHEADER;
        }
        for (auto& l:pending) {
            if (!get(l.profile) || !get(l.start) || !get(l.end) || !get(l.follow) || !get(l.id) ||
                !memchr(l.profile.group,0,64) || l.start<0 || l.end<=l.start ||
                unsigned(l.follow)>2u) return STG_E_INVALIDHEADER;
            if (l.id) {
                if (l.id<=previous || (next && l.id>=next) || l.follow) return STG_E_INVALIDHEADER;
                previous=l.id;
            }
            for (int value:l.profile.color) if (unsigned(value)>2000) return STG_E_INVALIDHEADER;
        }
        if (!Relief::Load(get,temp)) return STG_E_INVALIDHEADER;
        patches.swap(temp); expiry.swap(timers); lights.swap(pending); layerCount=total; nextLight=next;
        due=count ? 0 : INT64_MAX;
        schedule();
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}
void Draw(const TechnoClass& unit,const Rect& clip) {
    if (!RulesActive() || !LogicalSurface || !unit.IsActive || unit.IsInLimbo || unit.Deactivated ||
        unit.Cloak==CLOAKED || !unit.Techno_Type_Class()) return;
    const auto it=lamps.find(unit.Techno_Type_Class()->Name());
    if (it==lamps.end()) return;
    const auto* p=api();
    if (!p || !Map.In_Radar(unit.PositionCoord) || Map.Is_Shrouded(unit.PositionCoord) ||
        (Scen->Special.IsFogOfWar && Map.Is_Under_Fog(unit.PositionCoord)) || unit.In_Which_Layer()==LAYER_UNDERGROUND) return;
    if (unit.Fetch_RTTI()==RTTI_BUILDING && !static_cast<const BuildingClass&>(unit).IsPowerOnline()) return;
    const auto& b=it->second;
    Coord start=unit.Center_Coord();
    start.Z+=b.height;
    const auto facing=b.turret && unit.Techno_Type_Class()->IsTurretEquipped ? unit.SecondaryFacing.Current() : unit.PrimaryFacing.Current();
    const auto aim=Move_Coord(start,facing,b.distance);
    int hit[3]{};
    auto sample=[](int x,int y,int* floor,int* deck)->int32_t {
        Coord pos(x,y,0);
        if (!Map.In_Radar(pos) || Map.Is_Shrouded(pos) || (Scen->Special.IsFogOfWar && Map.Is_Under_Fog(pos))) return 0;
        *floor=Map.Get_Height_GL(pos);
        *deck=*floor+(Map[pos].IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
        return 1;
    };
    if (!p->trace(start.X,start.Y,start.Z,aim.X-start.X,aim.Y-start.Y,b.distance,sample,hit)) return;
    Point2D a,bottom;
    TacticalMap->Coord_To_Pixel(start,a);
    TacticalMap->Coord_To_Pixel(Coord(hit[0],hit[1],hit[2]),bottom);
    a+=TacticalRect.Top_Left(); bottom+=TacticalRect.Top_Left();
    const auto draw=[&](int x,int y,int width,int alpha) {
        Rect row=Intersect(Rect(x,y,width,1),clip);
        if (row.Width>0 && row.Height>0) LogicalSurface->Fill_Rect_Trans(row,RGBClass(b.color[0],b.color[1],b.color[2]),alpha);
    };
    const int radius=int(std::clamp<int64_t>(int64_t(b.cone)*30/256,4,120));
    const int height=(std::max)(1,radius/2);
    const bool depth=DepthBuffer && AlphaBuffer && LogicalSurface==CompositeSurface;
    const int plane=-TacticalMap->Z_Lepton_To_Pixel(hit[2])-2;
    auto illuminate=[&](int x,int y,int width) {
        // A native raster command evaluates every covered pixel against the
        // current scene depth, including in DX11 command order. It does not
        // write depth or require a CPU readback of the terrain and sprites.
        if (depth) {
            if (width>0) LogicalSurface->DrawRGBMultiplyingLine(TacticalRect,
                Point2D(x-TacticalRect.X,y-TacticalRect.Y),
                Point2D(x+width-TacticalRect.X,y-TacticalRect.Y),
                RGBClass(b.color[0],b.color[1],b.color[2]),.28f,plane,plane);
        } else draw(x,y,width,28);
    };
    // The ground disk can straddle a cliff or extend over a hidden cell.
    // Reuse one tile classification across its rows, merging adjacent spans.
    const BeamDepth z(a.X,a.Y,bottom.X,bottom.Y,-TacticalMap->Z_Lepton_To_Pixel(start.Z)-2,plane);
    Beam(a.X,a.Y,bottom.X,bottom.Y,radius,height,clip.Y,clip.Y+clip.Height,
        [&](int x,int y,int width,int opacity) {
            if (!depth) { draw(x,y,width,opacity); return; }
            const int left=(std::max)(x,clip.X),right=(std::min)(x+width,clip.X+clip.Width);
            if (left>=right) return;
            LogicalSurface->DrawRGBMultiplyingLine(TacticalRect,
                Point2D(left-TacticalRect.X,y-TacticalRect.Y),
                Point2D(right-TacticalRect.X,y-TacticalRect.Y),
                RGBClass(b.color[0],b.color[1],b.color[2]),opacity*.01f,z(left,y),z(right,y));
        });
    signed char coverage[15][15]{};
    auto visible=[&](int x,int y) {
        const int i=x-hit[0]/256+7,j=y-hit[1]/256+7;
        if (unsigned(i)>=15 || unsigned(j)>=15 || unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return false;
        auto& value=coverage[i][j];
        if (!value) {
            const Cell tile(x,y);
            int floor{},deck{};
            value=sample(x*256+128,y*256+128,&floor,&deck) && (depth || !Map[tile].Cell_Building()) &&
                (std::min)(std::abs(hit[2]-floor),std::abs(hit[2]-deck)) <=
                (Map[tile].Ramp ? LEVEL_LEPTON_H : LEVEL_LEPTON_H/2) ? 1 : -1;
        }
        return value>0;
    };
    const int first=(std::max)(-height,clip.Y-bottom.Y);
    const int last=(std::min)(height,clip.Y+clip.Height-1-bottom.Y);
    for (int y=first;y<=last;++y) {
        int r=int(radius*std::sqrt(1.-double(y*y)/(height*height)));
        const int left=(std::max)(-r,clip.X-bottom.X);
        const int right=(std::min)(r+1,clip.X+clip.Width-bottom.X);
        int start=left;
        GroundTiles(hit[0],hit[1],left,y,right-left,[&](int x,int cy,int pos,int n) {
            if (visible(x,cy)) return;
            if (start<pos) illuminate(bottom.X+start,bottom.Y+y,pos-start);
            start=pos+n;
        });
        if (start<right) illuminate(bottom.X+start,bottom.Y+y,right-start);
    }
}
}
