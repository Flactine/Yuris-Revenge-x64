// SPDX-License-Identifier: GPL-3.0-or-later
// Included by unit_spawn.cpp. Only the origin uses ObjectClass::Next.
#include "unit_hull.h"
#include "session.h"
#include <array>
#include <vector>

namespace GameExtensions::Hull {
namespace {
struct Spec {
    int length=1,width=1,climb=1,arc=0;
    double forward=0,lateral=0;
    bool rotates=true,lattice=false,assist=true,crush=true;
    Damage damage{true,false,false};
    std::array<std::vector<Cell>,8> cells,transit;
};
std::unordered_map<const TechnoTypeClass*,Spec> specs;
const Spec* Get(const TechnoTypeClass* type) {
    if (specs.empty()) return nullptr;
    const auto it=specs.find(type);
    return it==specs.end()?nullptr:&it->second;
}
void Raster(const Spec& s,double angle,std::vector<Cell>& out) {
    const double a=std::cos(angle),b=std::sin(angle);
    const double f=s.forward+(s.length%2 ? 0. : .5),r=s.lateral+(s.width%2 ? 0. : .5);
    if (s.lattice) {
        for (int i=0;i<s.length;++i) for (int j=0;j<s.width;++j) {
            const double u=f+i-(s.length-1)*.5,v=r+j-(s.width-1)*.5;
            out.emplace_back(int(std::round(u*b+v*a)),int(std::round(v*b-u*a)));
        }
    } else {
        const double dx=f*b+r*a,dy=r*b-f*a;
        const double w=(std::abs(b)*s.length+std::abs(a)*s.width)*.5;
        const double h=(std::abs(a)*s.length+std::abs(b)*s.width)*.5;
        // Sample only cell centres in the rotated bounding box, once per type.
        for (int y=int(std::ceil(dy-h-1e-9));y<=dy+h+1e-9;++y)
            for (int x=int(std::ceil(dx-w-1e-9));x<=dx+w+1e-9;++x)
                if (std::abs(x*b-y*a-f)<=s.length*.5+1e-9 &&
                    std::abs(x*a+y*b-r)<=s.width*.5+1e-9) out.emplace_back(x,y);
    }
}
void Unique(std::vector<Cell>& out) {
    out.emplace_back(0,0);
    std::sort(out.begin(),out.end(),[](const Cell& a,const Cell& b) {
        return a.Y==b.Y ? a.X<b.X : a.Y<b.Y;
    });
    out.erase(std::unique(out.begin(),out.end()),out.end());
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    if (type.Fetch_RTTI()!=RTTI_UNITTYPE) return;
    specs.erase(&type);
    Spec s;
    YR_HullPlanV1 p{};
    const bool bound=B3::Bind(YR_PLAN_HULL,cfg,type.Name(),p);
    if (bound && p.enabled==0) return;
    if (bound && p.enabled==1 && (p.rotates|p.lattice|p.assist|p.crush|p.per_cell|p.hit_all)<=1 &&
        p.length>=1 && p.length<=64 && p.width>=1 && p.width<=64 && p.length*p.width>1 &&
        unsigned(p.arc)<=360 && unsigned(p.climb)<=15 && std::abs(p.forward)<=64 && std::abs(p.lateral)<=64) {
        s.length=p.length; s.width=p.width; s.forward=p.forward; s.lateral=p.lateral;
        s.arc=p.arc; s.climb=p.climb; s.rotates=p.rotates!=0; s.lattice=p.lattice!=0;
        s.assist=p.assist!=0; s.crush=p.crush!=0;
        s.damage.perCell=p.per_cell!=0; s.damage.all=p.hit_all!=0;
    } else {
        if (!cfg.read) return;
        char text[96]{};
        auto disabled=[&](const char* key,bool fallback) {
            if (!cfg.read(cfg.context,YR_INI_MAP,"Phobos",key,text,sizeof text) &&
                !cfg.read(cfg.context,YR_INI_RULES,"Phobos",key,text,sizeof text)) return fallback;
            if (!_stricmp(text,"yes") || !_stricmp(text,"true") || !strcmp(text,"1")) return true;
            if (!_stricmp(text,"no") || !_stricmp(text,"false") || !strcmp(text,"0")) return false;
            return fallback;
        };
        if (disabled("MultiCell.Disabled",false) ||
            ((Session.Type==GAME_INTERNET || Session.Type==GAME_IPX) && disabled("MultiCell.DisabledInMultiplayer",true))) return;
        auto read=[&](const char* key) {
            return cfg.read(cfg.context,YR_INI_MAP,type.Name(),key,text,sizeof text) ||
                cfg.read(cfg.context,YR_INI_RULES,type.Name(),key,text,sizeof text);
        };
        auto flag=[&](const char* key,bool d) {
            if (read(key)) {
                if (!_stricmp(text,"yes") || !_stricmp(text,"true") || !strcmp(text,"1")) return true;
                if (!_stricmp(text,"no") || !_stricmp(text,"false") || !strcmp(text,"0")) return false;
            }
            return d;
        };
        auto number=[&](const char* key,auto d) {
            if (!read(key)) return d;
            auto value=d;
            const auto end=text+strlen(text);
            const auto parsed=std::from_chars(text,end,value);
            return parsed.ec==std::errc{} && parsed.ptr==end && std::isfinite(double(value)) ? value : d;
        };
        if (read("Foundation")) {
            const auto end=text+strlen(text);
            int l{},w{};
            const auto first=std::from_chars(text,end,l);
            if (first.ec==std::errc{} && first.ptr!=end && strchr("xX,",*first.ptr)) {
                const auto second=std::from_chars(first.ptr+1,end,w);
                if (second.ec==std::errc{} && second.ptr==end && l>=1 && l<=15 && w>=1 && w<=15)
                    s.length=l,s.width=w;
            }
        }
        s.length=number("Foundation.Length",s.length);
        s.width=number("Foundation.Width",s.width);
        if (s.length<1 || s.width<1 || s.length>64 || s.width>64 || s.width*s.length==1) return;
        s.forward=number("Foundation.PivotForward",0.);
        s.lateral=number("Foundation.PivotLateral",0.);
        if (std::abs(s.forward)>64 || std::abs(s.lateral)>64) return;
        s.lattice=read("Foundation.Raster") && !_stricmp(text,"lattice");
        s.rotates=flag("Foundation.Rotates",true);
        s.assist=flag("Foundation.TurnAssist",true);
        s.crush=flag("Foundation.Crush",true);
        s.arc=std::clamp(number("Foundation.FireArc",0),0,360);
        s.climb=std::clamp(number("Foundation.MaxClimb",1),0,15);
        s.damage.perCell=flag("Foundation.PerCellDamage",false);
        s.damage.all=flag("Foundation.HitAllCells",false);
    }
    constexpr double step=.78539816339744830962;
    for (int i=0;i<(s.rotates?8:1);++i) {
        Raster(s,i*step,s.cells[i]);
        Unique(s.cells[i]);
        if (s.rotates) {
            // Intermediate cells shared by both directions of one 45 degree turn.
            const int pieces=std::max(2,int(std::ceil(step*(s.length+s.width+
                2*(std::abs(s.forward)+std::abs(s.lateral))))));
            for (int j=1;j<pieces;++j) Raster(s,(i+double(j)/pieces)*step,s.transit[i]);
            Unique(s.transit[i]);
        }
    }
    specs.emplace(&type,std::move(s));
}
struct Entry { UnitClass* object; const TechnoTypeClass* type; Cell origin; int facing; bool deck; std::vector<int> keys; };
std::unordered_map<int,Entry> owners;
std::unordered_map<int,int> cells;
int Key(const Cell& c,bool bridge) { return c.X+MAP_CELL_W*(c.Y+(bridge ? MAP_CELL_H : 0)); }
bool Valid(const Cell& c) { return unsigned(c.X)<MAP_CELL_W && unsigned(c.Y)<MAP_CELL_H; }
void Clear() { cells.clear(); owners.clear(); }
}
Damage Hits(const UnitClass& u) {
    if (specs.empty()) return {};
    const auto* s=Get(u.Class);
    return s ? s->damage : Damage{};
}
std::span<const Cell> Shape(const TechnoTypeClass* t,int facing) {
    if (const auto* s=Get(t)) return s->cells[s->rotates ? facing&7 : 0];
    return {};
}
UnitClass* At(const Cell& c,bool bridge,bool extra) {
    if (cells.empty() || !Valid(c)) return nullptr;
    const auto it=cells.find(Key(c,bridge));
    if (it==cells.end()) return nullptr;
    const auto entry=owners.find(it->second);
    if (entry==owners.end() || (extra && entry->second.origin==c)) return nullptr;
    auto* u=entry->second.object;
    return TargetTracker[it->second]==u && u->IsActive && !u->IsInLimbo && u->Strength>0 && !u->DestructionSettled ? u : nullptr;
}
static void Erase(decltype(owners)::iterator it) {
    const int id=it->first;
    for (int key:it->second.keys) {
        auto slot=cells.find(key);
        if (slot!=cells.end() && slot->second==id) cells.erase(slot);
    }
    owners.erase(it);
}
void Remove(const UnitClass& u) {
    if (owners.empty()) return;
    const auto it=owners.find(u.Fetch_ID());
    if (it!=owners.end() && it->second.object==&u) Erase(it);
}
void Place(UnitClass& u) {
    const auto* s=Get(u.Class);
    if (!s || !u.IsActive || u.IsInLimbo || !u.IsDown || u.Strength<=0 || u.DiveDepth>0) {
        if (!owners.empty()) Remove(u);
        return;
    }
    const int facing=s->rotates ? int(u.PrimaryFacing.Current().Round_To_8())&7 : 0;
    const Cell origin=u.Get_Cell();
    const int id=u.Fetch_ID();
    const bool bridge=u.IsOnBridge;
    if (const auto it=owners.find(id);it!=owners.end()) {
        const auto& old=it->second;
        if (old.origin==origin && old.facing==facing && old.deck==bridge && old.object==&u && old.type==u.Class) return;
        Erase(it);
    }
    auto& owner=owners.emplace(id,Entry{&u,u.Class,origin,facing,bridge,{}}).first->second;
    owner.keys.reserve(s->cells[facing].size());
    for (const auto& offset:s->cells[facing]) {
        const Cell c(origin.X+offset.X,origin.Y+offset.Y);
        if (!Valid(c)) continue;
        const int key=Key(c,bridge);
        if (cells.emplace(key,id).second) owner.keys.push_back(key);
    }
}
namespace {
bool Free(const UnitClass& u,const Spec& s,const CellClass& center,const std::vector<Cell>& offsets,
    int dir,int height,const CellClass* from,bool check,bool bridge) {
    int low=center.Height,high=low;
    if (from && std::abs(int(from->Height)-low)>s.climb && !bridge && !from->IsUnderBridge) return false;
    // Only the proposed footprint/sweep is inspected. Stop on the first blocked cell.
    for (const auto& delta:offsets) {
        if (!delta.X && !delta.Y) continue;
        const Cell p(center.CellID.X+delta.X,center.CellID.Y+delta.Y);
        if (!Valid(p) || !Map.In_Radar(p)) return false;
        const auto& tile=Map[p];
        if (&tile==&InvalidCell || (bridge && !tile.IsBridgeTraversable)) return false;
        low=std::min(low,int(tile.Height));
        high=std::max(high,int(tile.Height));
        if (!bridge && high-low>s.climb) return false;
        if (const auto* other=At(p,bridge);other && other!=&u) return false;
        if (!s.crush && tile.Cell_Infantry(bridge)) return false;
        if (u.Can_Enter_Single(&tile,FacingType(dir),height,from,check)!=MOVE_OK) return false;
    }
    return true;
}
}
bool Fits(const UnitClass& u,const CellClass& dest,int dir,int height,const CellClass* from,bool check,bool bridge) {
    if (const auto* other=At(dest.CellID,bridge,true);other && other!=&u) return false;
    const auto* s=Get(u.Class);
    if (!s) return true;
    if (!s->crush && dest.Cell_Infantry(bridge)) return false;
    if (s->assist && s->rotates && unsigned(dir)<8 && from && from->CellID==u.Get_Cell() && !Turn(u,dir)) return false;
    const int facing=!s->rotates ? 0 : unsigned(dir)<8 ? dir : int(u.PrimaryFacing.Current().Round_To_8())&7;
    return Free(u,*s,dest,s->cells[facing],dir,height,from,check,bridge);
}
bool Turn(const FootClass& obj,int facing) {
    if (specs.empty() || obj.Fetch_RTTI()!=RTTI_UNIT || obj.IsInLimbo) return true;
    const auto& u=static_cast<const UnitClass&>(obj);
    const auto* s=Get(u.Class);
    if (!s || !s->rotates) return true;
    int current=int(u.PrimaryFacing.Current().Round_To_8())&7;
    const auto& center=Map[u.Get_Cell()];
    const int sign=((facing-current)&7)<=4 ? 1 : -1;
    const int level=center.Height+(u.IsOnBridge ? BRIDGE_CELL_HEIGHT : 0);
    while (current!=(facing&7)) {
        const int next=(current+sign)&7;
        if (!Free(u,*s,center,s->transit[sign>0?current:next],next,level,nullptr,true,u.IsOnBridge) ||
            !Free(u,*s,center,s->cells[next],next,level,nullptr,true,u.IsOnBridge)) return false;
        current=next;
    }
    return true;
}
bool Assist(const FootClass& obj) {
    if (specs.empty() || obj.Fetch_RTTI()!=RTTI_UNIT) return false;
    const auto* s=Get(static_cast<const UnitClass&>(obj).Class);
    return s && s->rotates && s->assist;
}
bool CanAim(const UnitClass& u,AbstractClass* target) {
    const auto* s=Get(u.Class);
    if (!s || !s->arc || !target) return true;
    const int diff=std::abs(int(short(u.GetTargetDirection(target).As_Int()-u.PrimaryFacing.Current().As_Int())));
    return B3::Choice(YR_DECIDE_AIM,u.Class->Name(),u.Fetch_ID(),Frame,
        720*diff<=65536*s->arc,0,1,diff,s->arc)!=0;
}
void Overrun(UnitClass& u) {
    const auto* s=Get(u.Class);
    if (!s || !s->crush || !u.IsActive || u.IsInLimbo) return;
    const int id=u.Fetch_ID();
    const Cell origin=u.Get_Cell();
    for (const auto& d:Shape(u.Class,u.PrimaryFacing.Current().Round_To_8())) {
        const Cell p(origin.X+d.X,origin.Y+d.Y);
        if (p==origin || !Valid(p) || !Map.In_Radar(p)) continue;
        u.Overrun_Square(p,false);
        if (TargetTracker[id]!=&u || !u.IsActive || u.IsInLimbo || u.Strength<=0) break;
    }
}
}
