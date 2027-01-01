// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/radial_view.h"
#include "rect.h"

class BuildingClass;
class Coord;
class RGBClass;
class Surface;
namespace YR::Display {
// The surface and clip are lexically scoped to this call. Concentric
// rings share the projection but retain their own colour, radius and flags.
class RadialRaster {
    Surface* dest;
    Rect clip;
    ECS::LinkPixel center;
    int tick;
public:
    explicit RadialRaster(const Coord& world);
    void Concentric(const RGBClass& color, int range, unsigned clock) const;
    void Draw(const RGBClass& color, float radius, bool sweep = false, bool shade = true,
        bool pixels = false, bool whole = true) const;
};
void Draw_Building_Radial(BuildingClass& building, bool sweep);
struct RadialPulses {
    ECS::RadialPulse placement, super;
};
void Draw_Radial_Views(RadialPulses& pulses);
} // namespace YR::Display
