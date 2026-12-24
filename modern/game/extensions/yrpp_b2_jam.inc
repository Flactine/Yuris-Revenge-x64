// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"
namespace GameExtensions::Battle::Jamming {
constexpr int Relation(bool same,unsigned slot,unsigned allies) noexcept {
    return same ? 1 : slot<32 && (allies&(1u<<slot)) ? 2 : 4;
}
inline bool Affects(int source,int type,int receiver,int relation,bool neutral=false) noexcept {
    const bool native=relation==4;
    if (!Enabled(YR_B_ECONOMY)) return native;
    // Both sides of a range change must evaluate the same immutable rule.
    // Use the snapshotted type and alliance, never a live owner or object.
    auto e=Native(YR_B_ECONOMY,native);
    e.kind=YR_B_ECON_JAM;
    e.type_index=source;
    e.instance=type;
    // Neutral is an additional match. An emitter's own house always
    // uses the self rule, even when both units belong to Neutral.
    e.position={receiver,relation,neutral && relation!=1};
    return Reduce(e,0,1)==1;
}
}
