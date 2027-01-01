// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled only for the native tactical view. Projection is screen-local.
static void Draw_Placement_Range(Tactical& view,BuildingTypeClass& form,const GameExtensions::RuleViews::PlacementGrid& grid)
{
    namespace range=GameExtensions::BuildRange;
    if (!PlayerPtr || !LogicalSurface || !grid.fill || range::Unlimited(PlayerPtr,&form) || !TacticalRect.Is_Valid() ||
        form.ToTile || *form.PowersUpBuilding || GameExtensions::RuleViews::ExtendedUpgrade(form.Name())) return;
    // Project the four viewport corners, including the terrain elevation margin
    // and a full footprint on either side. Scrolling changes the cache key.
    int l=MAP_CELL_W,t=MAP_CELL_H,r=-1,b=-1;
    for (int x:{0,TacticalRect.Width}) for (int y:{0,TacticalRect.Height+16*ISO_TILE_PIXEL_H/2}) {
        const auto xy=view.Pixel_To_Lepton(Point2D(view.TacPixelX+x,view.TacPixelY+y));
        const int cx=xy.X/CELL_LEPTON,cy=xy.Y/CELL_LEPTON;
        l=(std::min)(l,cx); r=(std::max)(r,cx);
        t=(std::min)(t,cy); b=(std::max)(b,cy);
    }
    l=(std::max)(0,l-1-form.Width()); r=(std::min)(MAP_CELL_W-1,r+1+form.Width());
    t=(std::max)(0,t-1-form.Height()); b=(std::min)(MAP_CELL_H-1,b+1+form.Height());
    if (r<l || b<t) return;
    const auto audience = YR::Display::Placement_Audience();
    const auto& layer = range::Preview(*PlayerPtr, form, l, t, r-l+1, b-t+1, grid.refresh, audience);
    if (LogicalSurface && !layer.visible.empty())
        YR::Display::Draw_Range_Cells(view, *LogicalSurface, TacticalRect, layer, grid);
}

YR::ECS::RangeAudience YR::Display::Placement_Audience() noexcept
{
    return {CurrentBattleView(), bool(Scen && Scen->Special.IsFogOfWar),
        bool(PlayerPtr && PlayerPtr->IsDefeated), bool(PlayerPtr && PlayerPtr->IsVisionary)};
}

void YR::Display::Draw_Range_Cells(Tactical& view, Surface& target, const Rect& clip,
    const GameExtensions::BuildRange::DisplayLayer& layer,
    const GameExtensions::RuleViews::PlacementGrid& grid)
{
    if (!PlayerPtr || !clip.Is_Valid() || layer.visible.empty() ||
        layer.owner != PlayerPtr->HeapID || layer.audience != Placement_Audience()) return;
    // Allocate before the first fill. On memory pressure omit this optional
    // overlay only, never a half-formed outline or a stale set of spans.
    static thread_local ECS::RangeSweep sweep;
    try { sweep.Begin(clip.Width, clip.Height, ISO_TILE_PIXEL_H/2, layer.boundaries); }
    catch (const std::bad_alloc&) { return; }

    const auto rgb = [&](int i) {
        const auto* c = grid.colors[i];
        return RGBClass(c[0], c[1], c[2]);
    };
    const RGBClass colors[]{rgb(0), rgb(1), rgb(2)};
    const auto opacity = grid.opacity;
    const int white = DSurface::Build_Hicolor_Pixel(255,255,255);
    const auto fill = [&](int y, const ECS::RangeSpan& row) {
        target.Fill_Rect_Trans(Rect(clip.X+row.left, clip.Y+y, row.end-row.left, 1), colors[row.color], opacity);
    };
    const auto dash = [&](ECS::LinkPixel a, ECS::LinkPixel b) {
        // XSurface::Draw_Line biases both endpoints to the clip itself.
        target.Draw_Line(clip, Point2D(a.x, a.y), Point2D(b.x, b.y), white);
    };

    // Cached coverage authorizes no new sight. Always sample the live tile
    // and current centre before projecting a previously classified cell.
    for (const auto item : layer.visible) {
        const auto* tile = Common::Space::Lookup(Map, Cell(layer.x + item.X(), layer.y + item.Y()));
        if (!tile || tile->Is_Shrouded()) continue;
        const auto center = tile->Center_Coord();
        Point2D c;
        if (Map.Is_Fogged(center) || !view.Coord_To_Pixel(center, c)) continue;
        const int color = grid.Color(item.State());
        sweep.Add({c.X,c.Y}, unsigned(color) < 3 ? color : -1, item.Sides(), fill);
    }
    sweep.Finish(fill,dash);
}
