// SPDX-License-Identifier: GPL-3.0-or-later
// Included from tactical.cpp. Resolve terrain, owners and placement policy on
// the game thread. Only numeric geometry reaches the shared sprite adapter.
namespace {
YR::ECS::PlacementGridView Cursor_Grid(const Tactical& view)
{
    return {{view.TacPixelX, view.TacPixelY}, ISO_TILE_PIXEL_W / 2, ISO_TILE_PIXEL_H / 2};
}

enum class ExtensionKind { Fence, Firestorm, Wall };
enum class ExtensionCell { Blocked, Free, End };

template<ExtensionKind Kind>
ExtensionCell Check_Extension_Cell(const CellClass& tile, BuildingTypeClass& form, HouseClass& player)
{
    if constexpr (Kind == ExtensionKind::Wall) {
        if (tile.Overlay != OVERLAY_NONE && tile.Overlay == form.ToOverlay->HeapID && tile.Owner == player.HeapID)
            return ExtensionCell::End;
    } else {
        const auto* building = tile.Cell_Building();
        if (building) {
            const bool match = building->Class && (Kind == ExtensionKind::Fence ?
                building->Class->IsLaserFencePost : building->Class->IsFirestormWall);
            if (match && building->House && building->House->Is_Player_Control()) return ExtensionCell::End;
            if constexpr (Kind == ExtensionKind::Fence) return ExtensionCell::Blocked;
        }
    }
    if constexpr (Kind == ExtensionKind::Fence) {
        return tile.Ramp || tile.Passability != PASSABLE_LAND || tile.Cell_Terrain(false) ?
            ExtensionCell::Blocked : ExtensionCell::Free;
    } else {
        return tile.Is_Clear_To_Build(form.Speed, &form, &player) ? ExtensionCell::Free : ExtensionCell::Blocked;
    }
}

template<ExtensionKind Kind>
void Draw_Extension_Lanes(const Tactical& view, bool zero, Cell origin, const ShapeSet* art)
{
    const auto* pending = Map.PendingObjectPtr;
    if (!pending || pending->RTTI != RTTI_BUILDING || !PlayerPtr || !LogicalSurface ||
        !NormalDrawer || !art || art->Get_Count() <= 0) return;
    auto* form = static_cast<const BuildingClass*>(pending)->Class;
    if (!form || (Kind == ExtensionKind::Wall && !form->ToOverlay)) return;

    // A straight lane cannot exceed one complete axis. Store only the
    // accepted heights. No second terrain walk and no unsent sprite queue.
    constexpr int capacity = MAP_CELL_W > MAP_CELL_H ? MAP_CELL_W : MAP_CELL_H;
    const int range = (std::min)(int(form->ThreatRange >> 8), capacity);
    if (range < 2) return;
    const auto grid = Cursor_Grid(view);
    const auto flags = ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75 |
        (zero ? SHAPE_ZERO_ALPHA : SHAPE_NONZERO_ALPHA));
    char heights[capacity];
    for (int i = 0; i < FACING_COUNT; i += FACING_COUNT / 4) {
        const auto step = AdjacentCell[i];
        Cell at = origin;
        for (int n = 0; n < range; ++n) {
            at = at + step;
            const auto* tile = YR::Common::Space::Lookup(Map, at);
            if (!tile) break;
            const auto result = Check_Extension_Cell<Kind>(*tile, *form, *PlayerPtr);
            if (result == ExtensionCell::Blocked) break;
            if (result == ExtensionCell::End) {
                if (n) grid.Lane(origin.X, origin.Y, step.X, step.Y, {heights, unsigned(n)},
                    [&](const PlacementSprite& sprite) {
                        Submit_Preview(*LogicalSurface, TacticalRect, *NormalDrawer, *art, sprite, flags);
                    });
                break;
            }
            heights[n] = tile->Height;
        }
    }
}
} // namespace

bool YR::Display::Draw_Placement_Footprint(const Tactical& view, const ObjectTypeClass& kind,
    const Cell* offsets, const Cell& origin, bool drawtrans, Cell& start)
{
    const auto* form = kind.Fetch_RTTI() == RTTI_BUILDINGTYPE ? static_cast<const BuildingTypeClass*>(&kind) : nullptr;
    const auto grid = Cursor_Grid(view);
    const bool custom = form && form->CustomFoundation;
    start = Cell(0, 0);
    auto draw = [&](Cell at) {
        // Rectangular cursors historically ignore tiles outside the diamond.
        // A missing custom tile, however, must suppress auto-extension.
        if (!Map.In_Radar(at)) return !custom;
        const auto* tile = Common::Space::Lookup(Map, at);
        if (!tile || (!tile->IsCursorHere && !tile->IsFoundationCopyHere)) return false;
        const auto ground = grid.Ground(at.X, at.Y);
        // The legacy method is non-const. Its source is the mutable Map.
        return const_cast<CellClass*>(tile)->Draw_Placement_Cursor(
            Point2D(ground.x - grid.halfWidth, ground.y), TacticalRect, drawtrans);
    };
    bool valid = true;
    if (custom) {
        if (!offsets) return false;
        for (; *offsets != REFRESH_EOL; ++offsets)
            valid = draw(origin + *offsets) && valid;
    } else {
        const bool gate = form && form->IsGate;
        if (gate) start = Cell(-1, -1);
        const Cell dims = gate ? Cell(3, 3) : Map.Get_Occupy_Dimensions(offsets);
        for (int x = start.X; x < dims.X; ++x) for (int y = start.Y; y < dims.Y; ++y)
            valid = draw(origin + Cell(x, y)) && valid;
    }
    return valid;
}

void Tactical::Draw_Fence_Placement(bool drawtrans, Cell cell)
{
    Draw_Extension_Lanes<ExtensionKind::Fence>(*this, drawtrans, cell, static_cast<const ShapeSet*>(DisplayClass::PlacementShapes));
}

void Tactical::Draw_Firestorm_Wall_Placement(bool drawtrans, Cell cell)
{
    Draw_Extension_Lanes<ExtensionKind::Firestorm>(*this, drawtrans, cell, static_cast<const ShapeSet*>(DisplayClass::PlacementShapes));
}

void Tactical::Draw_Wall_Placement(bool drawtrans, Cell cell)
{
    Draw_Extension_Lanes<ExtensionKind::Wall>(*this, drawtrans, cell, static_cast<const ShapeSet*>(DisplayClass::PlacementShapes));
}
