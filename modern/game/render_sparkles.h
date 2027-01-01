// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/sparkle_view.h"
#include "rect.h"

class Surface;
class Tactical;
namespace YR::Display {
// One call corresponds to one eligible visual tick, even for a tiny clip.
void Draw_Terrain_Sparkles(Tactical& view, Surface& dest, const Rect& area,
    const Rect& clip, unsigned milliseconds);
} // namespace YR::Display
