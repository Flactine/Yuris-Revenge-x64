// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Battle::Succession {
// Replace GetOriginalOwner's reverse lookup on defeat. Capture nodes have
// no unit index. Only the matching node may change its release destination.
template<class Actor,class Owner>
Owner* Original(Actor& unit,Owner* from,Owner* successor) {
    if (!successor || successor==from) return unit.GetOriginalOwner();
    if (unit.OriginallyOwnedByHouse==from) unit.OriginallyOwnedByHouse=successor;
    if (!unit.MindControlledBy || !unit.MindControlledBy->CaptureManager)
        return unit.GetOriginalOwner();
    auto& nodes=unit.MindControlledBy->CaptureManager->ControlNodes;
    for (int i=nodes.Count()-1;i>=0;--i) {
        auto* node=nodes[i];
        if (!node || node->Unit!=&unit) continue;
        if (node->OriginalOwner==from) node->OriginalOwner=successor;
        return node->OriginalOwner;
    }
    return nullptr;
}
}
