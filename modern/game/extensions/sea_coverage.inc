// SPDX-License-Identifier: GPL-3.0-or-later
#include "sea_coverage.h"
#include <array>
#include <unordered_set>
#include <vector>
namespace GameExtensions::Sea {
namespace {
struct Stamp { int x,y,r; unsigned owner; };
struct Pair { int up,down; };
std::array<std::vector<uint32_t>,32> grids;
std::unordered_map<const TechnoClass*,Stamp> live;
std::unordered_map<const TechnoTypeClass*,Pair> sounds;
std::unordered_set<const WeaponTypeClass*> vanilla;
struct Reader {
    const YR_SidebarConfigV2& config;
    char text[128]{};
    bool read(const char* section,const char* key) {
        text[0]=0;
        return config.read && (config.read(config.context,YR_INI_MAP,section,key,text,sizeof text) ||
            config.read(config.context,YR_INI_RULES,section,key,text,sizeof text));
    }
    bool flag(const char* section,const char* key) {
        return read(section,key) && (!_stricmp(text,"true") || !_stricmp(text,"yes") || !_stricmp(text,"on") || !strcmp(text,"1"));
    }
};
auto change(unsigned owner) {
    return [data=grids[owner].data()](I x,I y,L delta) {
        auto& n=data[y*MapLimits::Pitch+x];
        if (delta>0) ++n;
        else if (n) --n;
    };
}
}
void Reset() {
    live.clear(); sounds.clear(); vanilla.clear(); grids={}; enabled=false;
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& config,int depth) {
    type.SeaDepth=depth; type.SeaSensorRadius=0;
    Reader ini{config};
    if (depth>=0) enabled=true;
    if (ini.flag(type.Name(),"AntiSubmarine") && ini.flag("CombatDamage","EnhancedUnderwater") &&
        ini.read(type.Name(),"AntiSubmarine.Sight"))
        type.SeaSensorRadius=int(std::clamp<long>(strtol(ini.text,nullptr,10),0,723));
    if (depth<=0) return;
    auto sound=[&](const char* key)->int {
        if (!ini.read(type.Name(),key) && !ini.read("AudioVisual",key)) return -1;
        return *ini.text && _stricmp(ini.text,"none") ? VocClass::FindIndex(ini.text) : -1;
    };
    const Pair fx{sound("Submarine.ExposeSound"),sound("Submarine.HideSound")};
    if (fx.up>=0 || fx.down>=0) sounds.emplace(&type,fx);
}
void Weapon(const YR_SidebarConfigV2& config,const char* name,int index) {
    Reader ini{config};
    if (unsigned(index)<unsigned(Weapons.Count()) && ini.read(name,"Submarine.TargetActualDepth") &&
        (!_stricmp(ini.text,"no") || !_stricmp(ini.text,"false") || !strcmp(ini.text,"0")))
        vanilla.insert(Weapons[index]);
}
bool Tracks(const WeaponTypeClass* weapon) { return weapon && !vanilla.contains(weapon); }
void Sound(const UnitClass& boat,int direction) {
    auto i=sounds.find(boat.TClass);
    if (i==sounds.end()) return;
    int sound=direction>0 ? i->second.down : i->second.up;
    if (sound>=0) VocClass::PlayAt(sound,boat.PositionCoord);
}
void Remove(const TechnoClass& obj) {
    if (live.empty()) return;
    auto i=live.find(&obj);
    if (i==live.end()) return;
    const auto s=i->second;
    Coverage(s.x,s.y,s.r,change(s.owner),-1);
    live.erase(i);
}
void Update(const TechnoClass& obj) {
    const auto* type=obj.Techno_Type_Class();
    const auto c=obj.PositionCoord.As_Cell();
    if (!enabled || !type || type->SeaSensorRadius<=0 || !RulesActive() || !obj.House ||
        unsigned(obj.House->HeapID)>=grids.size() || !Valid(c.X,c.Y) || !obj.IsActive ||
        obj.IsInLimbo || obj.Strength<=0 || obj.IsSinking ||
        (obj.Fetch_RTTI()==RTTI_UNIT && static_cast<const UnitClass&>(obj).IsDeactivated())) {
        Remove(obj); return;
    }
    Stamp s{c.X,c.Y,type->SeaSensorRadius,unsigned(obj.House->HeapID)};
    auto i=live.find(&obj);
    if (i!=live.end()) {
        auto& old=i->second;
        if (old.owner==s.owner && old.r==s.r) {
            if (old.x!=s.x || old.y!=s.y) {
                Move(old.x,old.y,s.x,s.y,s.r,change(s.owner),1); old=s;
            }
            return;
        }
        Remove(obj);
    }
    if (grids[s.owner].empty()) grids[s.owner].resize(MapLimits::Pitch*MapLimits::Pitch);
    live.emplace(&obj,s);
    Coverage(s.x,s.y,s.r,change(s.owner),1);
}
void Rebuild() {
    live.clear(); grids={};
    if (!enabled || !RulesActive()) return;
    // References have just been restored. Only the native object list survives a save.
    for (int i=0;i<Technos.Count();++i)
        if (auto* obj=Technos[i]; obj && obj->TClass && obj->TClass->SeaSensorRadius>0) Update(*obj);
}
bool Submerged(const TechnoClass& obj) {
    if (!enabled || obj.Fetch_RTTI()!=RTTI_UNIT || !obj.TClass || obj.TClass->SeaDepth<0 ||
        !obj.TClass->Underwater || obj.IsOnBridge || !RulesActive()) return false;
    if (obj.TClass->SeaDepth) return static_cast<const UnitClass&>(obj).DiveDepth>0;
    const auto* tile=obj.Get_Cell_Ptr();
    return tile && (tile->Land_Type()==LAND_WATER || tile->Land_Type()==LAND_BEACH);
}
bool Visible(const TechnoClass& obj,const HouseClass* viewer) {
    if (int(obj.CloakDelay)>0 || viewer==obj.House) return true;
    if (!viewer || unsigned(viewer->HeapID)>=grids.size()) return false;
    if (obj.House && viewer->Is_Ally(obj.House) && obj.House->Is_Ally(viewer)) return true;
    const auto& grid=grids[unsigned(viewer->HeapID)];
    const auto c=obj.PositionCoord.As_Cell();
    return !grid.empty() && Valid(c.X,c.Y) && grid[c.Y*MapLimits::Pitch+c.X];
}
}
