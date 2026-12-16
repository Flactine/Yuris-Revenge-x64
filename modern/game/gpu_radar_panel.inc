// SPDX-License-Identifier: GPL-3.0-or-later
// Draw the radar header and the separate side-specific animation at their
// original positions. Each part has its own palette and an immutable visible
// copy. The spare is reusable after the next successful sidebar replacement.
namespace SpriteDetail {
thread_local std::shared_ptr<RadarPanel> spareHeader, spareAnimation;

bool Queue_Radar_Part(Surface& target, ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D position, bool header)
{
    if (!Can_Queue_Sidebar(target) || (sidebarPips && sidebarPips->target != &target)) return false;
    shape = Sidebar_Art(shape);
    const auto draw = Describe_Hud_Shape(target, convert, shape, frame, position, target.Get_Rect(), SHAPE_NORMAL);
    if (!draw) return false;
    auto& spare = header ? spareHeader : spareAnimation;
    if (spare.use_count() != 1) {
        try {
            spare = std::make_shared<RadarPanel>();
        } catch (const std::bad_alloc&) {
            return false;
        }
    }
    spare->Clear();
    if (!spare->Append_Shape(*draw)) return false;
    spare->frame = frame;

    if (sidebarPips) {
        const auto& pass = *sidebarPips;
        const auto& old = header ? pass.header : pass.animation;
        const auto& other = header ? pass.animation : pass.header;
        const Rect map = pass.Radar_Bounds();
        if (!header && old && !map.Is_Valid() && old->Same_Animation(*spare)) {
            convert.Set_Remap(nullptr);
            return true;
        }
        const bool transparent = reinterpret_cast<const SHPStruct*>(shape)->HasTransparency(frame);
        // Preserve the current base if a custom replacement does not cover it.
        if ((old && ((transparent && old->layers >= RadarPanel::MaxLayers) || !Contains(draw->dest, old->bounds))) ||
            (other && other->bounds.Is_Overlapping(draw->dest)) ||
            (pass.shapes && pass.shapes->Hits_Controls(draw->dest)) ||
            (map.Is_Valid() && (header ? map.Is_Overlapping(draw->dest) :
                (transparent || !Contains(draw->dest, map))))) {
            Materialize_Sidebar_Source();
            if (sidebarPips) return false;
        } else if (transparent && old) {
            spare->under = old;
            spare->layers = old->layers + 1;
        }
    }

    if (!sidebarPips) sidebarPips.emplace().target = &target;
    auto& pass = *sidebarPips;
    if (header) {
        pass.header.swap(spare);
    } else {
        pass.animation.swap(spare);
        pass.map = pass.view = Rect(0, 0, 0, 0);
        pass.radar = {};
        pass.overlays.reset();
        pass.gradients.reset();
        pass.ink = 0;
    }
    convert.Set_Remap(nullptr);
    pass.Update_Bounds();
    sidebarHudUsed = true;
    return true;
}
} // namespace

bool Queue_Radar_Header(Surface& target, ConvertClass& convert, const ShapeSet* shape,
    Point2D position, ShapeButtonClass& briefing, ShapeButtonClass& options)
{
    if (!Queue_Radar_Part(target, convert, shape, 0, position, true)) return false;
    // Reuse the existing control notifications, pressed/flash frame selection
    // and per-button fallback. Keep this pair separate from repair and sell.
    drawingRadarHeader = true;
    Draw_Sidebar_Commands(briefing, options);
    drawingRadarHeader = false;
    return true;
}

bool Queue_Radar_Animation(Surface& target, ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D position)
{
    return Queue_Radar_Part(target, convert, shape, frame, position, false);
}
