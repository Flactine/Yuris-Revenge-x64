// SPDX-License-Identifier: GPL-3.0-or-later
#include "sea_coverage.h"
#include "sea_traffic.h"
#include "warhead.h"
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
// Sparse, keyed by bound type identity. The existing finalization visits
// supply these keys without a second pass or a name lookup per impact.
struct Gun { bool rise; int aim,frames; };
std::unordered_map<const WeaponTypeClass*,Gun> guns;
std::unordered_map<const WarheadTypeClass*,ImpactRule> impacts;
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
    ResetRoutes();
    live.clear(); sounds.clear(); vanilla.clear(); grids={}; enabled=false;
    unified=false; guns.clear(); impacts.clear();
}
void Configure(const YR_SidebarConfigV2& config) {
    guns.clear(); impacts.clear();
    YR_UnitSwitchV1 plan{};
    unified=enabled && B3::Bind(YR_PLAN_SEA_RULES,config,"CombatDamage",plan) && plan.enabled==1;
}
void Warhead(const YR_SidebarConfigV2& config,const WarheadTypeClass& type) {
    YR_SeaImpactV1 p{};
    if (!B3::Bind(YR_PLAN_SEA_IMPACT,config,type.Name(),p) || p.damage_underwater>1 ||
        p.surface_on_hit>1 || p.surface_time< -1) {
        unified=false; // A partial provider must not change the whole ruleset.
        return;
    }
    impacts.erase(&type);
    if (p.damage_underwater || p.surface_on_hit)
        impacts.insert_or_assign(&type,ImpactRule{p.damage_underwater!=0,p.surface_on_hit!=0,p.surface_time});
}
ImpactRule Impact(const WarheadTypeClass* type) {
    const auto i=impacts.find(type);
    return i==impacts.end() ? ImpactRule{} : i->second;
}
bool Unified(const TechnoClass& obj) {
    if (!unified || obj.Fetch_RTTI()!=RTTI_UNIT) return false;
    const auto* type=obj.TClass;
    return type && type->Underwater && type->SeaDepth>=0 && RulesActive();
}
void Hold(UnitClass& unit,int frames) {
    if (frames<0) {
        const auto* p=Units::Traits(unit.TClass->Name());
        if (!p || !(p->flags&YR_DIVE_ENABLE)) return;
        frames=p->surface_delay;
    }
    unit.SurfaceDelay=(std::max)(unit.SurfaceDelay,frames);
}
bool NeedsSurface(const WeaponTypeClass* weapon) {
    const auto i=guns.find(weapon);
    return i!=guns.end() && i->second.rise;
}
void Fired(UnitClass& unit,const WeaponTypeClass* weapon) {
    const auto i=guns.find(weapon);
    if (i!=guns.end() && i->second.rise) Hold(unit,i->second.frames);
}
bool Allows(const WeaponTypeClass* weapon,int mode,bool nativeSlot) {
    if (!weapon || mode==6) return false;
    const auto i=guns.find(weapon);
    if (i!=guns.end() && i->second.aim>=0) return i->second.aim!=0;
    return mode!=0 && nativeSlot;
}
bool PreferSecondary(const TechnoClass& target,int mode) {
    const auto* type=target.TClass;
    return mode==1 || (mode==3 && (type->Organic || type->Unnatural)) ||
        (mode==4 && !type->Organic && type->Speed!=SPEED_HOVER);
}
static bool SubmarineWeapon(const TechnoClass* firer,const TechnoClass& target,const WeaponTypeClass* weapon) {
    // A detached projectile has no slot from which to infer anti-sub capability.
    if (!firer || !firer->TClass) return Allows(weapon,0);
    const int mode=firer->TClass->NavalTargeting;
    if (mode<1 || mode>4) return Allows(weapon,mode);
    const auto* native=PreferSecondary(target,mode) ? firer->SecondaryWeapon : firer->PrimaryWeapon;
    return Allows(weapon,mode,weapon==native);
}
bool CanTrack(const HouseClass* viewer,const TechnoClass& target,const WeaponTypeClass* weapon,const TechnoClass* firer) {
    if (!Submerged(target)) return true;
    return Visible(target,viewer) && SubmarineWeapon(firer,target,weapon);
}
bool CanAim(const TechnoClass& firer,const TechnoClass& target,const WeaponTypeClass* weapon) {
    if (!Unified(target)) return true;
    if (!firer.TClass) return false;
    if (Submerged(target)) return Visible(target,firer.House) && SubmarineWeapon(&firer,target,weapon);
    const int mode=firer.TClass->NavalTargeting;
    if ((mode!=2 && mode!=6) || target.IsOnBridge || target.In_Air()) return true;
    const auto* cell=target.Get_Cell_Ptr();
    return cell && cell->Land_Type()!=LAND_WATER && cell->Land_Type()!=LAND_BEACH;
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& config,int depth) {
    sounds.erase(&type);
    type.SeaDepth=depth; type.SeaSensorRadius=0;
    Reader ini{config};
    if (depth>=0) enabled=true;
    YR_SensorPlanV1 plan{};
    if (B3::Bind(YR_PLAN_SENSOR,config,type.Name(),plan) && plan.radius<=723 &&
        B3::Text(plan.up) && B3::Text(plan.down)) {
        type.SeaSensorRadius=int(plan.radius);
        if (depth>0) {
            const Pair fx{*plan.up ? VocClass::FindIndex(plan.up) : -1,
                          *plan.down ? VocClass::FindIndex(plan.down) : -1};
            if (fx.up>=0 || fx.down>=0) sounds.emplace(&type,fx);
        }
        return;
    }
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
    if (unsigned(index)>=unsigned(Weapons.Count()) || !Weapons[index]) return;
    vanilla.erase(Weapons[index]);
    if (unified) {
        guns.erase(Weapons[index]);
        YR_SeaWeaponV1 p{};
        if (!B3::Bind(YR_PLAN_SEA_WEAPON,config,name,p) || p.surface_to_fire>1 ||
            p.target_underwater< -1 || p.target_underwater>1 || p.surface_time< -1)
            unified=false;
        else if (p.surface_to_fire || p.target_underwater>=0)
            guns.insert_or_assign(Weapons[index],Gun{p.surface_to_fire!=0,p.target_underwater,p.surface_time});
    }
    YR_UnitSwitchV1 plan{};
    if (B3::Bind(YR_PLAN_DEPTH_WEAPON,config,name,plan) && plan.enabled<=1) {
        if (!plan.enabled) vanilla.insert(Weapons[index]);
        return;
    }
    if (ini.read(name,"Submarine.TargetActualDepth") &&
        (!_stricmp(ini.text,"no") || !_stricmp(ini.text,"false") || !strcmp(ini.text,"0")))
        vanilla.insert(Weapons[index]);
}
bool Tracks(const WeaponTypeClass* weapon) { return weapon && (vanilla.empty() || !RulesActive() || !vanilla.contains(weapon)); }
void Sound(const UnitClass& boat,int direction) {
    auto i=sounds.find(boat.TClass);
    if (i==sounds.end() || !RulesActive()) return;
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
// Unit and sensor restoration share the native Techno list. Neither an
// inactive game module nor a map without naval rules needs that pass here.
static bool PrepareRestore(bool rules) {
    ResetRoutes();
    live.clear(); grids={};
    return enabled && rules;
}
static void RestoreActor(TechnoClass& actor) {
    const auto* type=actor.Techno_Type_Class();
    if (!type) return;
    if (type->SeaSensorRadius>0) Update(actor);
    if (type->SeaDepth>0 && actor.Fetch_RTTI()==RTTI_UNIT)
        RestoreRoute(static_cast<UnitClass&>(actor));
}
bool Submerged(const TechnoClass& obj) {
    if (!enabled || obj.Fetch_RTTI()!=RTTI_UNIT || obj.IsOnBridge) return false;
    const auto* type=obj.TClass;
    if (!type || type->SeaDepth<0 || !type->Underwater || !RulesActive()) return false;
    if (type->SeaDepth) return static_cast<const UnitClass&>(obj).DiveDepth>0;
    if (unified && static_cast<const UnitClass&>(obj).SurfaceDelay>0) return false;
    const auto* tile=obj.Get_Cell_Ptr();
    return tile && (tile->Land_Type()==LAND_WATER || tile->Land_Type()==LAND_BEACH);
}
bool Visible(const TechnoClass& obj,const HouseClass* viewer) {
    if (!unified && (int(obj.CloakDelay)>0 || viewer==obj.House)) return true;
    if (!viewer) return false;
    if (viewer==obj.House) return true;
    if (unsigned(viewer->HeapID)>=grids.size()) return false;
    if (obj.House && viewer->Is_Ally(obj.House) && obj.House->Is_Ally(viewer)) return true;
    const auto& grid=grids[unsigned(viewer->HeapID)];
    const auto c=obj.PositionCoord.As_Cell();
    return !grid.empty() && Valid(c.X,c.Y) && grid[c.Y*MapLimits::Pitch+c.X];
}
}
