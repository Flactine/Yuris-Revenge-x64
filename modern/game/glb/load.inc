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
using ArtMap = std::unordered_map<const ObjectTypeClass*, std::unique_ptr<ModelArt>>;
static ArtMap* active = nullptr;
struct Styles {
    ArtMap entries;
    Styles() { active = &entries; }
    ~Styles() { active = nullptr; }
};
ModelArt* Find(const ObjectTypeClass* type)
{
    if (!active || active->empty()) return nullptr;
    const auto it = active->find(type);
    return it == active->end() ? nullptr : it->second.get();
}
void Release(const ObjectTypeClass* type)
{
    if (active) active->erase(type);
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
    static Styles styles;
    auto art = std::make_unique<ModelArt>();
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
    art->section=section;
    art->variants=std::move(variants);
    art->model = std::move(data);
    styles.entries[&type] = std::move(art);
    return true;
}
} // namespace YR::Glb
