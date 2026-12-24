// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "techno_ref.h"
#include "game/ares_conversion.h"
#include "globals.h"
#include "techno.h"
#include "house.h"
#include "super.h"
#include "suprtype.h"
#include "unittype.h"
#include "airctype.h"
#include "infatype.h"
#include <vector>
namespace GameExtensions::Battle::Delivery {
struct Match {
    YR_TechnoRefV1 ref;
    int from,owner,to;
};
inline TechnoTypeClass* Mobile(int kind,int id) {
    switch (kind) {
    case YR_TECHNO_UNIT: return unsigned(id)<unsigned(UnitTypes.Count()) ? UnitTypes[id] : nullptr;
    case YR_TECHNO_INFANTRY: return unsigned(id)<unsigned(InfantryTypes.Count()) ? InfantryTypes[id] : nullptr;
    case YR_TECHNO_AIRCRAFT: return unsigned(id)<unsigned(AircraftTypes.Count()) ? AircraftTypes[id] : nullptr;
    default: return nullptr;
    }
}
inline bool Commit(const Match& m) {
    auto* to=Mobile(m.ref.kind,m.to);
    if (!to || m.from==m.to) return false;
    const TechnoClass* actor=nullptr;
    YR_TechnoSnapshotV1 snap{};
    const int state=TechnoRefs::ResolveRef(&m.ref,m.from,actor,&snap);
    if ((state!=YR_TECHNO_OK && state!=YR_TECHNO_LIMBO) || snap.owner_id!=m.owner ||
        !actor->House || !actor->Is_Foot()) return false;
    // A valid contained actor is intentionally eligible. The engine only
    // touches active counters and map links for objects outside limbo.
    if (!Convert_Actor_Type(*const_cast<TechnoClass*>(actor),*to)) return false;
    const int after=TechnoRefs::ResolveRef(&m.ref,m.to,actor,&snap);
    return (after==YR_TECHNO_OK || after==YR_TECHNO_LIMBO) && snap.owner_id==m.owner;
}
inline void Launch(const SuperClass& sw,int x,int y,bool automatic) noexcept {
    if (!Enabled(YR_B_DELIVERY) || !sw.Class || !sw.House) return;
    auto e=Native(YR_B_DELIVERY,0,sw.House);
    e.kind=1;
    e.type_index=sw.Class->Fetch_Heap_ID();
    e.instance=sw.Fetch_ID();
    e.position={x,y,0};
    auto& s=e.data.scene;
    s.flags=automatic ? 1 : 0;
    s.type_name=sw.Class->Name();
    const int mask=Reduce(e,0,7);
    if (!mask) return;
    // Global conversion permits wildcard types and passengers, including
    // garrisons without map cells. No spatial or ownership count index
    // enumerates these. One native-order pass per opted-in successful shot.
    // Snapshot only actual changes so conversion side effects cannot change
    // iteration order or introduce a second conversion of the same actor.
    std::vector<Match> batch;
    try {
        e.kind=2;
        e.original=e.current=-1;
        for (int i=0,n=Technos.Count();i<n;++i) {
            const auto* actor=Technos[i];
            if (!actor || !actor->Is_Foot() || !actor->IsActive || actor->Strength<=0 ||
                actor->DestructionSettled || !actor->House || !actor->TClass) continue;
            e.target=Ref(actor);
            if (!e.target.registration || unsigned(e.target.kind)>2 || !(mask&(1<<e.target.kind))) continue;
            s.flags=(automatic ? 1 : 0)|(actor->IsInLimbo ? 2 : 0)|
                (actor->House==sw.House ? 4 : 0)|(sw.House->Is_Ally(actor->House) ? 8 : 0);
            s.resource=actor->TClass->Fetch_Heap_ID();
            s.type_name=actor->TClass->Name();
            s.observer=actor->House->Fetch_ID();
            const int next=Reduce(e,0,INT32_MAX);
            if (next!=s.resource && Mobile(e.target.kind,next))
                batch.push_back({e.target,s.resource,s.observer,next});
        }
    } catch (...) { return; } // no changes committed during selection
    for (const auto& row:batch) Commit(row);
}
}
