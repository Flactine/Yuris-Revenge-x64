// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "globals.h"
#include "yrpp_a_refs.h"
#include "yrpp_a_actions_api.h"
#include "../yrpp_module_protocol.h"
#include "overtype.h"
#include "tiberium.h"
#include "voc.h"
#include "yrpp_ref_hooks.h"
#include "game/common_scenario.h"
#include "house.h"
#include "houstype.h"
#include "teamtype.h"
#include "bullet.h"
#include "anim.h"
#include "particle.h"
#include "partsys.h"
#include "terrain.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "terrtype.h"
#include "ptype.h"
#include "psystype.h"
#include "animtype.h"
#include "bullettype.h"
#include "weapon.h"
#include "warhead.h"
#include "_warhead.h"
#include "suprtype.h"
#include <unordered_map>
#include <cstring>

namespace GameExtensions::References {
namespace {
namespace N=YR::Common;
struct Entry {
    const ObjectClass* object;
    uint64_t serial;
    uint32_t ordinal;
};
using Registry=std::unordered_map<int32_t,Entry>;
Registry live;
uint64_t serial{};
uint32_t tracking{},indexed{};
bool connecting{},saving{},restoring{},broken{};

uint32_t Kind(int type) noexcept {
    switch (type) {
    case RTTI_BULLET: return YR_REF_BULLET;
    case RTTI_ANIM: return YR_REF_ANIM;
    case RTTI_PARTICLE: return YR_REF_PARTICLE;
    case RTTI_PARTICLESYSTEM: return YR_REF_SYSTEM;
    case RTTI_TERRAIN: return YR_REF_TERRAIN;
    default: return 0;
    }
}
void Created(AbstractClass& a,int type,bool fromStream) noexcept {
    if (!N::OnSimulationThread() || broken || a.ID<=0) return;
    const auto phase=N::Scenario().phase;
    if (phase==N::Phase::Idle || phase==N::Phase::Clearing || (phase==N::Phase::Loading && !fromStream)) return;
    const uint32_t kind=Kind(type);
    if (!kind || !(tracking & (1u<<(kind-1)))) return;
    try {
        if (!++serial || !live.try_emplace(a.ID,Entry{static_cast<ObjectClass*>(&a),serial,UINT32_MAX}).second)
            broken=true;
    } catch (...) { broken=true; }
}
void Retired(const AbstractClass& a,int id) noexcept {
    if (id<=0 || !N::OnSimulationThread()) return;
    const auto it=live.find(id);
    if (it!=live.end() && it->second.object==&a) live.erase(it);
}
int32_t __cdecl Track(uint32_t mask) noexcept {
    if (!N::OnSimulationThread() || !connecting || !mask || (mask & ~uint32_t(YR_REF_ALL))) return 0;
    tracking|=mask;
    created=Created;
    retired=Retired;
    return 1;
}
template<class Fn> bool Vector(uint32_t kind,Fn fn) noexcept {
    switch (kind) {
    case YR_REF_BULLET:return fn(Bullets);
    case YR_REF_ANIM:return fn(Anims);
    case YR_REF_PARTICLE:return fn(Particles);
    case YR_REF_SYSTEM:return fn(ParticleSystems);
    case YR_REF_TERRAIN:return fn(Terrains);
    default:return false;
    }
}
bool Accessible() noexcept {
    if (!N::OnSimulationThread() || broken) return false;
    const auto phase=N::Scenario().phase;
    return phase==N::Phase::Running || (restoring && phase==N::Phase::Loading);
}
int32_t __cdecl Valid(const YR_ObjectRefV1* ref) noexcept { return ref && Resolve(*ref); }
int32_t __cdecl Persist(const YR_ObjectRefV1* ref,YR_SavedObjectV1* out) noexcept {
    if (!ref || !out || !N::OnSimulationThread() || !saving || !Resolve(*ref)) return 0;
    const auto bit=1u<<(ref->kind-1);
    // Save_Object_Vector writes exactly this order. Compute ordinals once per
    // requested family per capture. Deletion shifts indices, so maintaining
    // all suffix ordinals at runtime would cost a walk on every deletion.
    if (!(indexed&bit)) {
        if (!Vector(ref->kind,[](const auto& v){
            for (int i=0;i<v.Count();++i) {
                if (!v[i]) return false;
                auto it=live.find(v[i]->ID);
                if (it!=live.end() && it->second.object==v[i]) it->second.ordinal=uint32_t(i);
            }
            return true;
        })) return 0;
        indexed|=bit;
    }
    const auto& entry=live.find(ref->id)->second;
    if (!Vector(ref->kind,[&](const auto& v){
        return entry.ordinal<uint32_t(v.Count()) && v[entry.ordinal]==entry.object;
    })) return 0;
    *out={ref->kind,entry.ordinal,ref->id};
    return 1;
}
int32_t __cdecl Bind(const YR_SavedObjectV1* key,YR_ObjectRefV1* out) noexcept {
    if (!key || !out || !N::OnSimulationThread() || !restoring) return 0;
    YR_ObjectRefV1 ref{};
    if (!Find(key->kind,key->identity,&ref)) return 0;
    const auto* object=Resolve(ref);
    if (!object || !Vector(key->kind,[&](const auto& v){
        return key->ordinal<uint32_t(v.Count()) && v[key->ordinal]==object;
    })) return 0;
    *out=ref;
    return 1;
}
const char* TypeName(int32_t k,int32_t index,int* total=nullptr) noexcept {
    auto get=[&](const auto& v)->const char* {
        if (total) *total=v.Count();
        return index>=0 && index<v.Count() && v[index] ? v[index]->Name() : nullptr;
    };
    switch (k) {
    case YR_TYPE_INFANTRY:return get(InfantryTypes);
    case YR_TYPE_UNIT:return get(UnitTypes);
    case YR_TYPE_AIRCRAFT:return get(AircraftTypes);
    case YR_TYPE_BUILDING:return get(BuildingTypes);
    case YR_TYPE_TERRAIN:return get(TerrainTypes);
    case YR_TYPE_ANIM:return get(AnimTypes);
    case YR_TYPE_BULLET:return get(BulletTypes);
    case YR_TYPE_PARTICLE:return get(ParticleTypes);
    case YR_TYPE_SYSTEM:return get(ParticleSystemTypes);
    case YR_TYPE_WEAPON:return get(Weapons);
    case YR_TYPE_WARHEAD:return get(Warheads);
    case YR_TYPE_SUPER:return get(SuperWeaponTypes);
    case YR_CATALOG_TEAM:return total ? get(TeamTypes) : nullptr;
    case YR_CATALOG_COUNTRY:return total ? get(HouseTypes) : nullptr;
    case YR_CATALOG_OVERLAY:return total ? get(OverlayTypes) : nullptr;
    case YR_CATALOG_TIBERIUM:return total ? get(Tiberiums) : nullptr;
    case YR_CATALOG_SOUND:
        if (!total) return nullptr;
        *total=VocArray.Count();
        return index>=0 && index<*total && VocArray[index] && VocArray[index]->Voc ? VocArray[index]->Name() : nullptr;
    default:return nullptr;
    }
}
int32_t __cdecl SaveType(YR_WorldTypeV1 t,YR_SavedTypeV1* out) noexcept {
    if (!out || !N::OnSimulationThread() || !saving || !N::Scenario().Accepts(t.generation)) return 0;
    const char* name=TypeName(t.kind,t.index);
    if (!name || !*name || strnlen(name,sizeof(out->name))>=sizeof(out->name)) return 0;
    YR_SavedTypeV1 key{t.kind,t.index};
    std::memcpy(key.name,name,std::strlen(name)+1);
    *out=key;
    return 1;
}
int32_t __cdecl BindType(const YR_SavedTypeV1* key,YR_WorldTypeV1* out) noexcept {
    if (!key || !out || !N::OnSimulationThread() || !restoring || !key->name[0] ||
        !std::memchr(key->name,0,sizeof(key->name))) return 0;
    const char* name=TypeName(key->kind,key->index);
    if (!name || std::strcmp(key->name,name)) return 0;
    *out={N::Scenario().generation,key->kind,key->index};
    return 1;
}
bool House(int32_t slot,int32_t id) noexcept {
    return slot>=0 && slot<Houses.Count() && Houses[slot] && Houses[slot]->Fetch_ID()==id && id>0;
}
int32_t __cdecl SaveHouse(YR_WorldHouseV1 h,YR_SavedHouseV1* out) noexcept {
    if (!out || !N::OnSimulationThread() || !saving || !N::Scenario().Accepts(h.generation) || !House(h.slot,h.id)) return 0;
    *out={h.slot,h.id};
    return 1;
}
int32_t __cdecl BindHouse(const YR_SavedHouseV1* key,YR_WorldHouseV1* out) noexcept {
    if (!key || !out || !N::OnSimulationThread() || !restoring || !House(key->slot,key->id)) return 0;
    *out={N::Scenario().generation,key->slot,key->id};
    return 1;
}
}
int32_t Find(uint32_t kind,int32_t id,YR_ObjectRefV1* out) noexcept {
    if (!out || !kind || !Accessible()) return 0;
    auto it=live.find(id);
    if (it==live.end()) return 0;
    auto* obj=it->second.object;
    if (!obj->IsActive || obj->ID!=id || Kind(obj->Fetch_RTTI())!=kind) return 0;
    *out={N::Scenario().generation,it->second.serial,id,kind};
    return 1;
}
const ObjectClass* Resolve(const YR_ObjectRefV1& ref) noexcept {
    if (!ref.kind || !ref.registration || !Accessible() || ref.generation!=N::Scenario().generation) return nullptr;
    auto it=live.find(ref.id);
    if (it==live.end() || it->second.serial!=ref.registration) return nullptr;
    const auto* obj=it->second.object;
    return obj->IsActive && obj->ID==ref.id && Kind(obj->Fetch_RTTI())==ref.kind ? obj : nullptr;
}
int32_t __cdecl Catalog(int32_t kind,int32_t index,char* out,uint32_t capacity) noexcept {
    if (!N::OnSimulationThread() || !ModuleProtocol::binding) return -1;
    int total=-1;
    const auto* name=TypeName(kind,index,&total);
    int result=-1;
    if (index==-1) result=total;
    else if (name && *name && out) {
        const auto size=std::strlen(name)+1;
        if (size<=capacity) {
            std::memcpy(out,name,size);
            result=1;
        }
    }
    if (ModuleProtocol::ready) {
        ModuleProtocol::Mix(0x43415431u);
        ModuleProtocol::Mix(uint32_t(kind));
        ModuleProtocol::Mix(uint32_t(index));
        ModuleProtocol::Mix(uint32_t(result));
        if (index>=0 && result==1) ModuleProtocol::Text(name);
    }
    return result;
}
int32_t __cdecl CopyType(YR_WorldTypeV1 t,char* out,uint32_t capacity) noexcept {
    if (!out || !N::OnSimulationThread() || !N::Scenario().Accepts(t.generation)) return 0;
    auto* name=TypeName(t.kind,t.index);
    if (!name) return 0;
    const auto n=std::strlen(name)+1;
    if (n>capacity) return 0;
    std::memcpy(out,name,n);
    return 1;
}
void Reset(bool disconnect) noexcept {
    Registry{}.swap(live);
    indexed=0;
    saving=restoring=broken=false;
    if (disconnect) {
        tracking=0;
        connecting=false;
        created=nullptr;
        retired=nullptr;
    }
}
void Connecting(bool value) noexcept { connecting=value; }
void Saving(bool value) noexcept { saving=value; indexed=0; }
void Restoring(bool value) noexcept { restoring=value; }
const YR_ReferencesV1* Service() noexcept {
    static constexpr YR_ReferencesV1 table{sizeof(table),Track,Find,Valid,Persist,Bind,SaveType,BindType,SaveHouse,BindHouse};
    return &table;
}
}
