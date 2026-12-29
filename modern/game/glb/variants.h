// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "model.h"

namespace YR::Glb {
// Per-type, immutable once the art has been published. Numeric slots are
// game turret/stage numbers, not weapon numbers or GLB node indices.
struct Variants {
    enum class Mode { Single, Mount, Gattling };
    Mode mode=Mode::Single;
    int emptyHull=-1;
    std::vector<PartIds> slots;

    PartIds Select(int slot,bool undocked) const noexcept {
        const int body=undocked && emptyHull>=0 ? emptyHull : 0;
        if (slots.empty()) return {body,1,2};
        if (unsigned(slot)>=slots.size()) {
            if (mode==Mode::Mount) return {body,-1,-1};
            slot=0;
        }
        return {body,slots[slot][1],slots[slot][2]};
    }

    template<class Get>
    const char* Read(Config& cfg,bool turret,int mounts,bool gat,int stages,bool alternate,Get get) {
        mode=gat ? Mode::Gattling : mounts>0 ? Mode::Mount : Mode::Single;
        const int count=gat ? stages : mounts;
        if (count<0 || count>127 || (gat && !count)) return "invalid variant count";
        if (!turret && mode==Mode::Mount) return "missing turret flag";
        cfg.nodes[0]=get("Model3D.Body","body");
        cfg.nodes[1]=get("Model3D.Turret",turret ? "tur" : "");
        cfg.nodes[2]=get("Model3D.Barrel","");
        if (count) {
            cfg.nodes[1]=get("Model3D.Turret.0",cfg.nodes[1].c_str());
            cfg.nodes[2]=get("Model3D.Barrel.0",cfg.nodes[2].c_str());
        }
        if (turret!=!cfg.nodes[1].empty() || (!turret && !cfg.nodes[2].empty()))
            return "turret mismatch";
        // Repeated slots can reference one rigid mesh. Each distinct node
        // is decoded once and shares the model-wide geometry/texel caps.
        auto add=[&](const std::string& node) {
            if (node.empty()) return -1;
            for (int i=0;i<3;++i) if (cfg.nodes[i]==node) return i;
            for (int i=0;i<int(cfg.extraNodes.size());++i)
                if (cfg.extraNodes[i]==node) return i+3;
            cfg.extraNodes.push_back(node);
            return 2+int(cfg.extraNodes.size());
        };
        if (alternate) {
            emptyHull=add(get("Model3D.NoSpawnAlt",""));
            if (emptyHull<3) return "missing or conflicting NoSpawnAlt node";
        }
        if (count) slots.push_back(DefaultParts);
        for (int i=1;i<count;++i) {
            auto suffix="."+std::to_string(i);
            auto top=get(("Model3D.Turret"+suffix).c_str(),gat ? cfg.nodes[1].c_str() : "");
            auto gun=get(("Model3D.Barrel"+suffix).c_str(),gat ? cfg.nodes[2].c_str() : "");
            if (gun=="-") gun.clear();
            if (top=="-" && !gat && gun.empty()) {
                slots.push_back({0,-1,-1});
                continue;
            }
            if (turret!=!top.empty() || (!turret && !gun.empty())) return "missing or invalid turret slot";
            const int a=add(top), b=add(gun);
            if (a==0 || b==0 || (a>=0 && (a==b || a==emptyHull)) || (b>=0 && b==emptyHull))
                return "conflicting model parts";
            slots.push_back({0,a,b});
        }
        return nullptr;
    }
};
}
