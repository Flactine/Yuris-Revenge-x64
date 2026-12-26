// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "houstype.h"
#include "session.h"
#include "observer_sight.h"
#include "selection_visuals.h"

namespace GameExtensions::Battle::RadarStyle {
inline int Read(int kind,int viewer,const HouseClass* owner,const AbstractClass* actor,
                int original,int limit) noexcept {
    if (viewer<0 || !Enabled(YR_B_UI_OPTION)) return original;
    auto e=Native(YR_B_UI_OPTION,original,owner,actor);
    e.kind=kind;
    e.instance=viewer;
    if (kind==YR_B_UI_STEALTH) {
        if (!owner || !e.owner.generation || unsigned(viewer)>=unsigned(Houses.Count()) ||
            unsigned(e.owner.slot)>=unsigned(Houses.Count()) || Houses[e.owner.slot]!=owner) return original;
        const auto* h=Houses[viewer];
        if (!h || !h->Class || int(h->HeapID)!=viewer) return original;
        auto& a=e.data.audience;
        a.subject=e.owner;
        a.viewer=HouseKey(h);
        a.relation=owner==h ? 1 : owner->Is_Ally(h) ? 2 : 3;
        e.type_index=YR_B_STEALTH_FACTS |
            (h->Class->IsMultiplayPassive ? YR_B_STEALTH_NEUTRAL : 0) |
            (ObserverCards::viewed>=0 || Session.MultiplayerObserver ? YR_B_STEALTH_OBSERVER : 0);
    }
    return Reduce(e,kind==YR_B_UI_STEALTH ? 0 : -1,limit);
}
inline int Viewer(int local) noexcept {
    return ObserverCards::viewed>=0 ? ObserverCards::viewed : local;
}
inline int Ink(const HouseClass* visible,int viewer) noexcept {
    const auto& ui=SelectionVisuals::config;
    if (ui.unified && ui.radar && visible && visible->Class)
        return ui.ink[SelectionVisuals::Relation(visible,viewer)];
    return visible ? Read(YR_B_UI_RADAR,viewer,visible,nullptr,-1,0xffffff) : -1;
}
inline int Scheme(const HouseClass* visible,int viewer,int count) noexcept {
    const auto& ui=SelectionVisuals::config;
    if (ui.unified && visible && visible->Class) {
        const int scheme=ui.schemes[SelectionVisuals::Relation(visible,viewer)];
        return unsigned(scheme)<unsigned(count) ? scheme : visible->Scheme;
    }
    return visible && count>0 ? Read(YR_B_UI_REMAP,viewer,visible,nullptr,-1,count-1) : -1;
}
}
