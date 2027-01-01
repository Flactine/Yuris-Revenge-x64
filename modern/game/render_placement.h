// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/placement_view.h"
#include "draw.h"

class ObjectTypeClass;
class BuildingTypeClass;
class Cell;
class Tactical;
struct YR_UnitSpawnDisplayV1;
struct YR_PreviewV1;

namespace GameExtensions::BuildRange { struct DisplayLayer; }
namespace GameExtensions::RuleViews { struct PlacementGrid; }
namespace YR::ECS { struct RangeAudience; }
namespace YR::Display {
inline void Submit_Preview(Surface& target, const Rect& clip, ConvertClass& palette, const ShapeSet& image,
    const ECS::PlacementSprite& sprite, ShapeFlags_Type flags)
{
    Draw_Shape(target, palette, &image, sprite.frame, Point2D(sprite.at.x, sprite.at.y),
        clip, flags, nullptr, sprite.depth);
}

// Game-thread producers, also exercised by the game-linked HUD fixture.
ECS::RangeAudience Placement_Audience() noexcept;
void Draw_Cursor_Image(Tactical& view, const BuildingTypeClass& form, Cell origin, const YR_PreviewV1& art);
void Draw_Range_Cells(Tactical& view, Surface& target, const Rect& clip,
    const GameExtensions::BuildRange::DisplayLayer& layer,
    const GameExtensions::RuleViews::PlacementGrid& grid);
bool Draw_Placement_Footprint(const Tactical& view, const ObjectTypeClass& kind, const Cell* offsets,
    const Cell& origin, bool drawtrans, Cell& start);
void Draw_Deploy_Corners(Tactical& view);
void Draw_Hub_Ghost(const BuildingTypeClass& form, const Cell& at, bool allowed);
void Draw_Hub_Status(const BuildingTypeClass& form, const Cell& at, bool allowed,
    std::int64_t remaining, int total, const YR_UnitSpawnDisplayV1& style);
} // namespace YR::Display
