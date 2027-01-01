// SPDX-License-Identifier: GPL-3.0-or-later
// Included by tactical.cpp. Keep the visual clock and native PixelFX on
// the game thread. Only the final screen points cross the draw boundary.
namespace YR::Display {
namespace {
class SparkleRaster {
    Surface& dest;
    unsigned char* pixels{};
    int pitch{};
    bool tried{};

    bool Lock()
    {
        if (!tried) {
            tried = true;
            SpriteLockScope lock(&dest);
            pixels = static_cast<unsigned char*>(dest.Lock());
            if (pixels) pitch = dest.Stride();
        }
        return pixels != nullptr;
    }
public:
    explicit SparkleRaster(Surface& surface) : dest(surface) {}
    SparkleRaster(const SparkleRaster&) = delete;
    SparkleRaster& operator=(const SparkleRaster&) = delete;
    ~SparkleRaster() { if (pixels) dest.Unlock(); }

    void operator()(const ECS::SparklePoint* points, unsigned count)
    {
        for (unsigned i = 0; i < count; ++i) {
            const auto& p = points[i];
            const Rect dot(p.x, p.y, 1, 1);
            if (Try_Queue_Fill(dest, dot, p.color) || !Lock()) continue;
            // Preserve ordering with earlier or overlapping queued draws.
            SpriteAccessScope access(&dest, dot);
            reinterpret_cast<unsigned short*>(pixels + std::ptrdiff_t(p.y) * pitch)[p.x] = p.color;
        }
    }
};
} // namespace

void Draw_Terrain_Sparkles(Tactical& view, Surface& dest, const Rect& area,
    const Rect& clip, unsigned milliseconds)
{
    if (dest.Bytes_Per_Pixel() != 2) return;
    const auto elapsed = int((std::min)(milliseconds, 1000u));
    const auto bounds = Intersect(dest.Get_Rect(), clip);
    ECS::SparkleRun run;
    SparkleRaster paint(dest);
    // Tile traversal has exactly the original ascending row and (1,-1)
    // column order. Changing that order would assign rand() to other cells.
    Walk_Terrain<ECS::GroundPass::Tile>(view, area, [&](const TerrainSample& site) {
        auto& tile = Map[site.id];
        if (!tile.IsVisible || tile.IsBridgeSurface || tile.Cell_Occupier()) return;
        const bool water = tile.Land_Type() == LAND_WATER;
        if ((!water && tile.Overlay == OVERLAY_NONE) || tile.Is_Shrouded()) return;
        const int ore = tile.Overlay != OVERLAY_NONE && tile.Tiberium_Value() != 0;
        if (!water && !ore) return;
        auto*& fx = tile.PixelFX;
        if (!fx) fx = new (std::nothrow) PixelFXClass(ore);
        else if (fx->Phase >= 0x2000) fx->Init(ore);
        // Delay counts down off-clip, but brightness advances only on-screen.
        if (!fx || !fx->Expire(elapsed) || !bounds.Is_Valid()) return;
        const auto box = tile.Cell_Render_Rect_At(site.Bounds(view, tile), false);
        const Point2D at(box.X + box.Width / 2 + fx->OffsetX, box.Y + box.Height / 2 + fx->OffsetY);
        if (!bounds.Is_Point_Within(at)) return;
        fx->Update(elapsed);
        run.Emit({at.X, at.Y, static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(
            fx->Current[0], fx->Current[1], fx->Current[2]))}, paint);
    });
    run.Finish(paint);
}
} // namespace YR::Display
