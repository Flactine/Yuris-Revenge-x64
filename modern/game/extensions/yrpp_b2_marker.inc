// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b.h"

class TechnoClass;
namespace GameExtensions::Battle::Marker {
constexpr bool Visible(bool disguised,bool hidden,bool shroud,bool fog) noexcept {
    return !disguised && !hidden && !shroud && !fog;
}
inline int Dispatch(YR_BEventV1& event,const YR_BRenderV1& canvas,int phase) noexcept {
    event.kind=phase;
    event.data.marker.render=&canvas;
    if (event.data.marker.measure && event.data.marker.portrait)
        event.data.marker.flags|=YR_B_MARKER_DETAILS;
    const int mask=Reduce(event,0,YR_B_HIDE_BAR|YR_B_HIDE_BOARD|YR_B_HIDE_PIPS);
    event.data.marker.render=nullptr;
    event.data.marker.measure=nullptr;
    event.data.marker.portrait=nullptr;
    event.data.marker.sprites=nullptr;
    event.data.marker.brackets=nullptr;
    event.data.marker.flags&=~uint32_t(YR_B_MARKER_DETAILS|YR_B_MARKER_SPRITES);
    return phase==YR_B_MARKER_BEFORE ? mask : 0;
}
int Paint(const TechnoClass&,int x,int y,bool native,int phase) noexcept;
}
