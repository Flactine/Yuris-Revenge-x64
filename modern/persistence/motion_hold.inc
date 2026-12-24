// SPDX-License-Identifier: GPL-3.0-or-later
// Included only by saveload.cpp. Each family uses the same ordinal as
// Save_Vector. Heap slots and tracker registrations are not save keys.
#include "motion_hold.h"
namespace NativeSave::Motion {
namespace {
template<class F> bool Family(int kind,F&& fn) {
    switch (kind) {
    case RTTI_UNIT: return fn(::Units,0);
    case RTTI_INFANTRY: return fn(::Infantry,1);
    case RTTI_AIRCRAFT: return fn(::Aircraft,2);
    case RTTI_BUILDING: return fn(::Buildings,3);
    case RTTI_TERRAIN: return fn(::Terrains,4);
    case RTTI_BULLET: return fn(::Bullets,5);
    case RTTI_ANIM: return fn(::Anims,6);
    case RTTI_PARTICLE: return fn(::Particles,7);
    case RTTI_PARTICLESYSTEM: return fn(::ParticleSystems,8);
    case RTTI_WAVE: return fn(::Waves,9);
    default: return false;
    }
}
bool Decode(Key key,AbstractClass*& out) {
    out=nullptr;
    if (!key.kind) return !key.ordinal && !key.identity;
    if (key.ordinal<0) return false;
    if (key.kind==RTTI_CELL) {
        if (key.identity || key.ordinal>=Map.Array.Length() || key.ordinal>=MAP_CELL_TOTAL) return false;
        auto* cell=Map.Array[key.ordinal];
        if (!cell || cell->CellID.X!=key.ordinal%MAP_CELL_W || cell->CellID.Y!=key.ordinal/MAP_CELL_W) return false;
        out=cell;
        return true;
    }
    return Family(key.kind,[&](const auto& objects,int) {
        if (key.ordinal>=objects.Count()) return false;
        auto* object=objects[key.ordinal];
        if (!object || object->Fetch_RTTI()!=key.kind || object->Fetch_ID()!=key.identity) return false;
        out=object;
        return true;
    });
}
}
bool Scope::Encode(const AbstractClass* object,Key& key) {
    key={};
    if (!object) return true;
    key.kind=int(object->Fetch_RTTI());
    if (key.kind==RTTI_CELL) {
        const auto c=static_cast<const CellClass*>(object)->CellID;
        if (unsigned(c.X)>=MAP_CELL_W || unsigned(c.Y)>=MAP_CELL_H) return false;
        key.ordinal=c.Y*MAP_CELL_W+c.X;
        return key.ordinal<Map.Array.Length() && Map.Array[key.ordinal]==object;
    }
    return Family(key.kind,[&](const auto& objects,int bit) {
        if (!(indexed&(1u<<bit))) {
            // Only at save, once per referenced family. Runtime deletions
            // shift ordinals, so a permanent ordinal cache would require
            // updating an entire suffix on each deletion.
            for (int i=0;i<objects.Count();++i)
                if (!objects[i] || !ordinals.emplace(objects[i],i).second) return false;
            indexed|=1u<<bit;
        }
        const auto it=ordinals.find(object);
        if (it==ordinals.end() || it->second>=objects.Count() || objects[it->second]!=object) return false;
        key.ordinal=it->second;
        key.identity=object->Fetch_ID();
        return true;
    });
}
HRESULT Scope::Write(IStream* stream,const FootClass& actor) try {
    Pair keys{};
    if (!Encode(actor.HeldSpeedDestination,keys.destination) || !Encode(actor.HeldSpeedTarget,keys.target))
        return STG_E_INVALIDHEADER;
    return Write_Exact(stream,&keys,sizeof(keys));
} catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
HRESULT Scope::Stage(IStream* stream,FootClass& actor) try {
    Pair keys{};
    const HRESULT result=Read_Exact(stream,&keys,sizeof(keys));
    if (FAILED(result)) return result;
    pending.push_back({&actor,keys});
    return S_OK;
} catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
bool Scope::Resolve() {
    // Only suspended actors are staged. Validate every reference before
    // publishing any, while scenario ownership is still transactional.
    for (auto& p:pending)
        if (!p.actor->SpeedHeld || p.actor->HeldSpeedDestination || p.actor->HeldSpeedTarget ||
            !Decode(p.keys.destination,p.destination) || !Decode(p.keys.target,p.target)) return false;
    for (const auto& p:pending) {
        p.actor->HeldSpeedDestination=p.destination;
        p.actor->HeldSpeedTarget=p.target;
    }
    pending.clear();
    return true;
}
}
