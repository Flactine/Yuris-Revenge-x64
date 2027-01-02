// SPDX-License-Identifier: GPL-3.0-or-later
// Included by gpu_sprite_batch.cpp inside YR::Display, alongside the retained HUD.

// A credit digit can extend into the radar header by two blank rows.
// Trim only proven padding before testing overlap and retaining the run.
static const HudShapeDraw& Credit_Glyph(const HudShapeDraw& glyph, HudShapeDraw& trimmed)
{
    if (!sidebarPips || !sidebarPips->panels || sidebarPips->panels->runs.empty()) return glyph;
    const auto& run = sidebarPips->panels->runs.back();
    if (!run || run->part != SidebarPanelScope::Credits || run->commands.empty()) return glyph;
    const auto& background = run->commands.front();
    if (background.mode != SceneRasterMode::IndexedSprite && background.mode != SceneRasterMode::LitSprite)
        return glyph;
    const int height = background.y + background.height - glyph.dest.Y;
    const int extra = glyph.dest.Height - height;
    const int bits = glyph.leadSkip + glyph.dest.Width;
    if (height <= 0 || extra < 1 || extra > 2 || bits > 8) return glyph;

    // Try_Queue_Glyph already advanced the pointer to the clipped first byte.
    const auto* tail = glyph.pixels + std::size_t(height) * glyph.sourceStride;
    const unsigned mask = (0xffu >> glyph.leadSkip) & (0xffu << (8 - bits));
    if ((tail[0] & mask) || (extra == 2 && (tail[glyph.sourceStride] & mask))) return glyph;
    trimmed = glyph;
    trimmed.dest.Height = height;
    return trimmed;
}

static bool Queue_Panel_Draw(Surface& target, const HudShapeDraw& source)
{
    auto* scope = SidebarPanelScope::current;
    if (!scope || &target != SidebarSurface || target.Is_Direct_Draw() ||
        DSurface::Get_Primary_Color_Mode() != COLORMODE_565) return false;
    if (sidebarPips && sidebarPips->target != &target) return false;
    HudShapeDraw trimmed;
    const auto& draw = source.mode == SceneRasterMode::GlyphMask &&
        scope->part == SidebarPanelScope::Credits && scope->started ? Credit_Glyph(source, trimmed) : source;
    // Independent overlays publish last. Resolve an older overlapping one
    // before inserting art at its location.
    if (sidebarPips && ((sidebarPips->shapes && sidebarPips->shapes->Hits_Controls(draw.dest)) ||
        sidebarPips->Hits_Radar_Art(draw.dest) ||
        (sidebarPips->Radar_Bounds().Is_Valid() && draw.dest.Is_Overlapping(sidebarPips->Radar_Bounds())))) {
        if (!Resolve_Sidebar_Area(draw.dest)) return false;
    }
    if (!sidebarPips) sidebarPips.emplace().target = &target;
    auto& pass = *sidebarPips;
    auto& panels = pass.panels;
    try {
        if (!panels) panels = std::make_shared<SidebarPanels>();
        else if (panels.use_count() != 1) {
            panels = std::make_shared<SidebarPanels>(*panels);
            panels->Compact();
        }
        if (scope->started && !panels->runs.empty() && panels->runs.back() &&
            panels->runs.back()->part == scope->part && panels->runs.back().use_count() == 1) {
            if (!panels->runs.back()->Append(draw)) return false;
        } else {
            if (panels->runs.size() >= SidebarPanels::Limit) panels->Compact();
            // A custom transparent skin may keep depending on the old pixels.
            // Bound that history by resolving the oldest dependency.
            if (panels->runs.size() >= SidebarPanels::Limit) {
                if (!Resolve_Panels(panels->runs.front()->bounds)) return false;
                if (!sidebarPips || !panels || panels->runs.size() >= SidebarPanels::Limit) return false;
            }
            auto run = std::make_shared<SidebarHudShapes>();
            run->part = scope->part;
            if (!run->Append(draw)) return false;
            auto& last = panels->latest[scope->part];
            panels->runs.push_back(std::move(run));
            if (last && panels->runs.back()->Covers(panels->runs[last - 1]->bounds))
                panels->runs[last - 1].reset();
            last = static_cast<unsigned>(panels->runs.size());
            scope->started = true;
        }
        panels->bounds = Hud_Union(panels->bounds, draw.dest);
        pass.Update_Bounds();
        sidebarHudUsed = true;
        return true;
    } catch (const std::bad_alloc&) {
        if (!pass.bounds.Is_Valid()) sidebarPips.reset();
        return false;
    }
}

// Color-only overlays can cross the command bar above the tactical Z/A
// rings. They sample neither ring, including during clipped software replay.
bool Queue_Scene_Art(Surface& target, const HudShapeDraw& art)
{
    if (&target != CompositeSurface || target.Is_Direct_Draw() || !DepthBuffer || !AlphaBuffer ||
        !art.palette || batch.capturing || (target.Is_Locked() && !PrimitiveBatchScope::Covers(&target))) return false;
    BatchAppend append;
    try {
        if (!Append_Hud_Shape_Rows(art, Store_Bytes, [](auto row) { batch.rows.push_back(row); })) return false;
        // Store_Table captures the live converter's original RGB row for Hud,
        // or its explicit displayed-565 fallback, before Draw_It may mutate it.
        const auto command = Hud_Shape_Command(art, append.firstRow, SpriteRasterCommand::NoShade,
            Store_Table(art.palette, 256, SceneColors888::Role::Hud));
        batch.Queue({command, {&target}});
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

bool Try_Queue_Panel_Art(Surface& target, ConvertClass& convert, const ShapeSet* shape, int frame,
    const Point2D& point, const Rect& window, ShapeFlags_Type flags)
{
    if (!SidebarPanelScope::current || !batch.frameActive || !Sprites_Enabled()) return false;
    const auto part = SidebarPanelScope::current->part;
    const bool scene = part == SidebarPanelScope::CommandBar || part == SidebarPanelScope::TacticalMarker;
    if (!scene && !Can_Queue_Sidebar(target)) return false;
    if (part == SidebarPanelScope::TacticalMarker) {
        // The RLE 50% blitter ignores ZERO/NONZERO. A Phobos building
        // preview can use that blend even when its grid uses 25% or 75%.
        flags = ShapeFlags_Type(flags & ~(SHAPE_ZERO_ALPHA | SHAPE_NONZERO_ALPHA));
    }
    const auto draw = Describe_Hud_Shape(target, convert, shape, frame, point, window, flags);
    // Raw 50% markers still need the native per-pixel alpha test.
    if (part == SidebarPanelScope::TacticalMarker && draw && draw->sourceStride &&
        draw->mode == SceneRasterMode::Blend50) return false;
    return draw && (scene ? Queue_Scene_Art(target, *draw) : Queue_Panel_Draw(target, *draw));
}

bool Try_Queue_Cameo_Backdrop(Surface& target, Rect box)
{
    if (!Can_Queue_Sidebar(target) || target.Bytes_Per_Pixel() != 2) return false;
    box = Intersect(target.Get_Rect(), box);
    return !box.Is_Valid() || Queue_Panel_Draw(target,
        {box, nullptr, nullptr, 0, 0, 0, SceneRasterMode::HudShade, 255u - 0xafu});
}

// Borrow verified source rows only until the synchronous append. Clipping
// changes the sampled width but never the stride of the owner's image.
static ::AresUI::PictureColorsView Borrow_Picture_Colors(const Surface& image, const Rect& samples,
    const unsigned char* pixels, int pitch)
{
    if (requestRgb888 && pitch > 0) return ::AresUI::BorrowPictureColors(image, samples, pixels, pitch);
    return {};
}

bool Try_Queue_Panel_Image(Surface& target, const Surface& image, Rect dest, bool transparent)
{
    if (!SidebarPanelScope::current || !Can_Queue_Sidebar(target) || &target == &image ||
        image.Bytes_Per_Pixel() != 2 || image.Is_Direct_Draw() || target.Bytes_Per_Pixel() != 2 ||
        dest.Width != image.Get_Width() || dest.Height != image.Get_Height()) return false;
    auto src = image.Get_Rect();
    if (!XSurface::Clip_Software_Copy(dest, target.Get_Rect(), target.Get_Rect(), src, image.Get_Rect(),
        image.Get_Rect())) return false;
    const auto* pixels = static_cast<const unsigned char*>(image.Lock(src.Top_Left()));
    if (!pixels) return false;
    const auto high = Borrow_Picture_Colors(image, src, pixels, image.Stride());
    const bool queued = Queue_Panel_Draw(target, {dest, pixels, nullptr, image.Stride(), 0, 0,
        SceneRasterMode::HudImage, transparent ? 1u : 0u, high});
    image.Unlock();
    return queued;
}
