// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/debug_log.h"
#include "game/glb/render.h"
#include <memory>
#include <cmath>
#include "session.h"
#include "voxdrsys.h"

namespace YR::Glb {
inline bool ReadAsset(const char* name, const char* ext, int limit, Bytes& bytes)
{
    const size_t len = std::strlen(name);
    if (len <= 4 || len >= 127 || _stricmp(name + len - 4, ext) ||
        std::strpbrk(name, "/\\:*?\"<>|") || std::strstr(name, "..")) return false;
    CCFileClass file(name);
    if (!file.Is_Available() || !file.Open(FileClass::READ)) return false;
    int size = file.Size();
    if (size < 28 || size > limit) return false;
    bytes.resize(size);
    return file.Read(bytes.data(), size) == size;
}

// A render-only association, deliberately outside serialized type layouts.
// Created on the game thread and invalidated by the existing art lifecycle.
struct Source { const ObjectTypeClass* type{}; };
struct Borrowed { std::shared_ptr<Source> source; int slot{}; bool logged{}; };
struct Styles;
static Styles* active=nullptr;
struct Styles {
    std::unordered_map<const ObjectTypeClass*,std::unique_ptr<ModelArt>> entries;
    std::unordered_map<const ObjectTypeClass*,std::shared_ptr<Source>> sources;
    std::unordered_map<const ObjectTypeClass*,Borrowed> debris;
    Styles() { active=this; }
    ~Styles() { active=nullptr; }
};
static Styles& Registry() { static Styles styles; return styles; }
ModelArt* Find(const ObjectTypeClass* type)
{
    if (!active || active->entries.empty()) return nullptr;
    const auto it=active->entries.find(type);
    return it==active->entries.end() ? nullptr : it->second.get();
}
void Release(const ObjectTypeClass* type)
{
    if (!active) return;
    active->entries.erase(type);
    active->debris.erase(type);
}
void Retire(const ObjectTypeClass* type)
{
    if (!active) return;
    auto it=active->sources.find(type);
    if (it==active->sources.end()) return;
    it->second->type=nullptr;
    active->sources.erase(it);
}
void Share(const ObjectTypeClass* type,const ObjectTypeClass* source,int slot)
{
    if (Session.Type!=GAME_NORMAL && Session.Type!=GAME_SKIRMISH) return;
    auto& styles=Registry();
    if (!source) {
        styles.debris[type]={nullptr,-1};
        return;
    }
    auto& link=styles.sources[source];
    if (!link) link=std::make_shared<Source>(Source{source});
    styles.debris[type]={link,slot};
}
// A reload replaces art but keeps the type. Destruction detaches its link
// in constant time, even if a new type reuses the same address.
ModelArt* Debris(const ObjectTypeClass* type,int& slot,const VoxelDataStruct*& native)
{
    if (!active) return nullptr;
    auto it=active->debris.find(type);
    if (it==active->debris.end()) return Find(type);
    auto& binding=it->second;
    // Save files keep the sharing flag but no render registry pointers.
    // Resolve once after all techno types have finished loading.
    if (binding.slot<0) {
        const auto* id=type->Name();
        const auto* owner=RuleINI ? RuleINI->Get_TechnoType(id,"ShareSource") : nullptr;
        int layer=-1;
        if (owner) layer=RuleINI->Get_Bool(id,"ShareBodyData",false) ? 0 :
            RuleINI->Get_Bool(id,"ShareTurretData",false) ? 1 :
            RuleINI->Get_Bool(id,"ShareBarrelData",false) ? 2 : -1;
        if (layer<0) { active->debris.erase(it); return nullptr; }
        Share(type,owner,layer);
    }
    if (!binding.source) return nullptr;
    auto* source=binding.source->type;
    if (!source) { native=nullptr; return nullptr; }
    native=binding.slot==0 ? &source->Voxel : binding.slot==1 ? &source->AuxVoxel : &source->AuxVoxel2;
    auto* art=Find(source);
    if (!art) return nullptr;
    const int selected=DebrisSlot(art->role,binding.slot);
    if (selected<0 || !art->model.Get(selected).triangles) return nullptr;
    slot=selected;
    if (!binding.logged) {
        binding.logged=true;
        DebugLog::Write("GLB [%s] shared debris from %s slot=%d",type->Name(),art->section.c_str(),slot);
    }
    return art;
}

bool Fetch(const char* section, ObjectTypeClass& type, Role role)
{
    if (Session.Type!=GAME_NORMAL && Session.Type!=GAME_SKIRMISH) return false;
    char filename[128]{};
    int len = ArtINI.Get_String(section, "Model3D", "", filename, sizeof filename);
    if (!len) return false;
    auto fail = [&](const char* reason) {
        DebugLog::Write("GLB [%s] fallback to VXL: %s", section, reason);
        return false;
    };
    Config cfg;
    auto get = [&](const char* key, const char* fallback = "") {
        char value[256]{};
        ArtINI.Get_String(section, key, fallback, value, sizeof value);
        return std::string(value);
    };
    Variants variants;
    std::array<const char*,3> keys = {"Model3D.Body.HVA", "Model3D.Turret.HVA", "Model3D.Barrel.HVA"};
    if (role==Role::Vehicle) {
        auto& unit=static_cast<UnitTypeClass&>(type);
        if (const auto* reason=variants.Read(cfg,unit.IsTurretEquipped,unit.TurretCount,unit.IsGattling,
                                            unit.WeaponStages,unit.NoSpawnAlt,get)) return fail(reason);
    } else keys=RigidNodes(cfg,role,get);
    cfg.animation=get("Model3D.Animation");
    if (role==Role::Vehicle || role==Role::Aircraft)
        cfg.move=get("Model3D.Animation.Move");
    if (role!=Role::Projectile && role!=Role::Debris)
        cfg.fire=get("Model3D.Animation.Fire");
    cfg.ticks=TICKS_PER_SECOND;
    cfg.team = get("Model3D.TeamColorMaterial");
    cfg.teams = get("Model3D.TeamColorMaterials");
    cfg.scale = float(ArtINI.Get_Float(section, "Model3D.Scale", 1.0));
    char tail;
    if (sscanf(get("Model3D.Origin", "0,0,0").c_str(), "%f , %f , %f %c",
        &cfg.origin[0], &cfg.origin[1], &cfg.origin[2], &tail) != 3) return fail("bad origin");
    for (int i = 0; i < 256; ++i) {
        char key[40];
        sprintf(key, "Model3D.Palette.%d", i);
        const auto color = ArtINI.Get_Int(section, key, 0);
        if (color < 0 || color > 255) return fail("bad palette index");
        cfg.overrides[i] = static_cast<unsigned char>(color);
        cfg.palette[3*i] = VoxelRGBColors[i].Red;
        cfg.palette[3*i+1] = VoxelRGBColors[i].Green;
        cfg.palette[3*i+2] = VoxelRGBColors[i].Blue;
    }
    Bytes bytes;
    if (!ReadAsset(filename, ".glb", MaxFile, bytes)) return fail("invalid or missing GLB");
    auto data = Import(std::move(bytes), cfg);
    if (!data.error.empty()) return fail(data.error.c_str());

    for (int i = 0; i < 3 && keys[i]; ++i) {
        auto animation = get(keys[i]);
        if (animation.empty()) continue;
        Bytes frames;
        if (!ReadAsset(animation.c_str(), ".hva", 40 + 48 * 4096, frames) ||
            !DecodeMotion(frames, data.parts[i])) return fail("invalid single-layer motion");
    }
    if (variants.emptyHull>=0) {
        auto animation=get("Model3D.NoSpawnAlt.HVA");
        if (!animation.empty()) {
            Bytes frames;
            if (!ReadAsset(animation.c_str(),".hva",40+48*4096,frames) ||
                !DecodeMotion(frames,data.extra[variants.emptyHull-3])) return fail("invalid NoSpawnAlt motion");
        }
    }
    if (!cfg.animation.empty()) {
        DebugLog::Write("GLB [%s] clip %s ticks=%u/%u/%u",section,cfg.animation.c_str(),
            unsigned(data.parts[0].clip.size()),unsigned(data.parts[1].clip.size()),
            unsigned(data.parts[2].clip.size()));
    }
    const auto& body = data.parts[0];
    int size[3];
    for (int i=0; i<3; ++i)
        size[i] = (std::max)(1,int(std::ceil(body.hi[i])-std::floor(body.lo[i])));
    if (role==Role::Vehicle || role==Role::Aircraft) {
        auto& mobile=static_cast<TechnoTypeClass&>(type);
        mobile.MaxSize=(std::max)({8,size[0],size[1],size[2]});
        mobile.VoxelCenterX=size[0]*.5f;
        mobile.VoxelCenterY=size[1]*.5f+.5f;
    }
    DebugLog::Write("GLB [%s] direct mesh %s, triangles %u/%u/%u, team %u/%u/%u", section, filename,
        body.triangles, data.parts[1].triangles, data.parts[2].triangles,
        body.remapped, data.parts[1].remapped, data.parts[2].remapped);
    DebugLog::Write("GLB [%s] RGB material lighting, reference=%u level=%u", section,
                    data.neutral,data.level);
    DebugLog::Write("GLB [%s] normal map batches=%u generated tangent batches=%u", section,
        body.normalBatches+data.parts[1].normalBatches+data.parts[2].normalBatches,
        body.generated+data.parts[1].generated+data.parts[2].generated);
    DebugLog::Write("GLB [%s] emissive batches=%u/%u/%u", section,
                    body.emitters,data.parts[1].emitters,data.parts[2].emitters);
    auto& styles=Registry();
    auto art = std::make_unique<ModelArt>();
    art->role=role;
    if (auto lamps=get("Model3D.Headlights"); role==Role::Vehicle && !lamps.empty()) {
        float nose,side,reach;
        if (sscanf(lamps.c_str(),"%f , %f , %f %c",&nose,&side,&reach,&tail)==3) {
            nose=(nose-cfg.origin[2])*cfg.scale;
            side*=cfg.scale;
            reach*=cfg.scale;
            if (std::abs(nose)<=255 && side>=0 && side<=128 && reach>=8 && reach<=256)
                art->headlights={nose,side,reach};
        }
        if (!art->headlights[2]) DebugLog::Write("GLB [%s] invalid headlights, disabled",section);
    }
    if (!variants.slots.empty() || variants.emptyHull>=0)
        DebugLog::Write("GLB [%s] variants: mounts=%u stages=%u emptyHull=%d extraNodes=%u",section,
            unsigned(variants.mode==Variants::Mode::Mount ? variants.slots.size() : 0),
            unsigned(variants.mode==Variants::Mode::Gattling ? variants.slots.size() : 0),
            variants.emptyHull,unsigned(data.extra.size()));
    art->hasMove=!cfg.move.empty();
    art->section=section;
    art->variants=std::move(variants);
    art->model = std::move(data);
    styles.entries[&type] = std::move(art);
    return true;
}
} // namespace YR::Glb
