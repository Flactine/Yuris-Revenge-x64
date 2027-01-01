// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/tactical_links.h"
#include "rect.h"
#if defined(YR_X64_DX11)
#include "render_effect.h"
#endif

class Coord;
class DSurface;
class Surface;

namespace YR::Display {
#if defined(YR_X64_DX11)
// Short-lived producer guard only. A virtual coordinate or a color extension
// can cancel a link, replace its endpoints or retire the current camera.
// Revalidate the shared registry before dereferencing either borrowed end.
class LinkQuery {
    EffectFrame frame;
    unsigned long long registration;
    int count;
    unsigned layers;
    const HouseClass* viewer;
public:
    LinkQuery() noexcept;
    bool Current() const noexcept;
};
#endif

// Synchronous surface adapters. The producer resolves visibility and entity
// relationships before passing numeric data to these functions.
ECS::OrderLink ProjectOrderLink(const Coord& start, const Coord& end, int pixel);
void SubmitOrderLink(const ECS::OrderLink& link, DSurface& target, const Rect& clip);
void SubmitMindLink(const ECS::MindLink& link, DSurface& target, const Rect& clip);
void SubmitHubLink(const ECS::HubLink& link, Surface& target, const Rect& clip);
void SubmitAirstrikeLink(const ECS::AirstrikeLink& link, DSurface& target, const Rect& clip);
}
