// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_cameo.inc"
#include "game/ares_ui.h"
#include "shapeset.h"
#include "msanim.h"
#include "surface.h"
#include "extension_host.h"
#include "rtti.hh"

namespace GameExtensions::Battle::Cameo {
// Marker portraits run inside a provider callback. Copy just the five
// scenario basenames while dispatch is permitted, never surfaces or pointers.
struct PortraitArt {
    uint64_t revision{};
    Art global,unit,infantry,aircraft,building;
    const Art& Category(int type) const {
        switch (type) {
        case RTTI_UNITTYPE: return unit;
        case RTTI_INFANTRYTYPE: return infantry;
        case RTTI_AIRCRAFTTYPE: return aircraft;
        default: return building;
        }
    }
};
inline PortraitArt portraits{};
// A reload or a different spelling can produce a different reference
// to the same placeholder. Native SHP references carry the filename.
inline bool Placeholder(const ShapeSet* shape) {
    if (!shape) return true;
    const auto* header=static_cast<const SHPStruct*>(static_cast<const void*>(shape));
    if (header->Flags!=-1) return false;
    const char* file=static_cast<const SHPReference*>(header)->Filename;
    return file && !_stricmp(file,"XXICON.SHP");
}
struct Image {
    Surface* picture;
    const ShapeSet* shape;
    int frame;
};
// Use the theater caches for both successful loads and misses. Do not
// retain extension-owned names, or replace a valid normal/veteran icon.
inline Image Resolve(Surface* picture,const ShapeSet* shape,const HouseClass* owner,
                     int type,int id,bool selected=false,bool grey=false,bool locked=false) {
    const Image original{picture,shape,0};
    if (picture) return original;
    if (!Placeholder(shape)) return original;
    const bool prepared=portraits.revision && portraits.revision==GameModule().ServiceRevision();
    // Nested drawing cannot dispatch. A provider may also accept per-card
    // requests but decline the global query, or vice versa.
    auto art=InCallback() ? Art{} : Read(0,owner,type,id,grey,locked);
    if (!*art.name && prepared) art=portraits.global;
    // Mix replaces a valid global SHP at load time, before testing XXICON
    // for a per-category selection PCX. A missing SHP leaves XXICON intact.
    if (*art.name && !art.pcx) {
        auto* replacement=static_cast<const ShapeSet*>(AresUI::Shape(art.name));
        if (replacement && art.frame<replacement->Get_Count() &&
            replacement->Get_Width()==60 && replacement->Get_Height()==48)
            return {nullptr,replacement,art.frame};
    }
    const auto pcx=[](const Art& a)->Surface* {
        auto* image=a.pcx ? AresUI::Picture(a.name) : nullptr;
        return image && image->Get_Width()==60 && image->Get_Height()==48 ? image : nullptr;
    };
    if (selected && prepared) {
        if (auto* image=pcx(portraits.Category(type))) return {image,nullptr,0};
    }
    if (auto* image=pcx(art)) return {image,nullptr,0};
    return original;
}
}
