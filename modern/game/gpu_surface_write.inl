// SPDX-License-Identifier: GPL-3.0-or-later
// Included beside the color-only primitives in gpu_sprite_batch.cpp.

static bool Can_Queue_Surface_Write(Surface& dest)
{
    // A copy scope transfers the backing pixels as well as forwarding the
    // original draws. A replay or an escaped Lock must see immediate stores.
    return !copyScope && !batch.capturingTerrain && Can_Queue_Primitive(&dest) &&
        Requires_Access(&dest) && !pixelBorrows.Exposed(&dest) &&
        typeid(dest) == typeid(DSurface) && !dest.Is_Direct_Draw();
}

bool Try_Queue_Surface_Pixel(Surface& dest, const Point2D& point, unsigned short color)
{
    // A point in the next pan's exposed strip survives on the retained
    // backing surface even when the foreground command list is discarded.
    if (&dest != CompositeSurface || batch.base.Tracks(&dest) || !Can_Queue_Surface_Write(dest)) return false;
    return Queue_Fill(dest, {point.X, point.Y, 1, 1}, color, 0);
}

static bool Can_Snapshot_Surface(Surface& dest, const Surface& source)
{
    // Pan swaps the tile and composite roles after copying their CPU bases.
    // Only native memory surfaces and live, engine-owned PCX snapshots
    // have the synchronous lock contract. Unknown derived types stay rejected.
    return &source != TileSurface && Can_Queue_Surface_Write(dest) &&
        (typeid(source) == typeid(DSurface) || typeid(source) == typeid(BSurface) ||
            ::AresUI::HasPictureColors(source)) &&
        !source.Is_Direct_Draw() && source.Bytes_Per_Pixel() == 2;
}

// Step floor((skip+i)*src/dst) relative to the first clipped sample. Both
// remainders are below INT_MAX, so one unsigned addition suffices per step.
struct SurfaceSampleStep {
    unsigned whole, fraction, divisor, phase;

    SurfaceSampleStep(unsigned src, unsigned dst, unsigned skip)
        : whole(src / dst), fraction(src % dst), divisor(dst),
          phase(unsigned(std::uint64_t(skip) * src % dst)) {}

    bool Fits(unsigned count, unsigned samples) const
    {
        const std::uint64_t steps = count - 1;
        return whole * steps + (phase + fraction * steps) / divisor + 1 == samples;
    }

    unsigned Advance()
    {
        phase += fraction;
        const unsigned carry = phase >= divisor;
        if (carry) phase -= divisor;
        return whole + carry;
    }
};

struct SurfaceScale {
    unsigned sourceWidth, destWidth, phase;
    SurfaceSampleStep y;
};

static void Append_Scaled_Rows(const HudShapeDraw& draw, SurfaceSampleStep step, unsigned size)
{
    // One descriptor per output line. Copy each sampled source span once,
    // even on enlarged images. The shader owns all horizontal addressing.
    const auto* src = draw.pixels;
    auto* high = draw.image888.pixels;
    SpriteRasterRow row{};
    for (int y = 0; y < draw.dest.Height; ++y) {
        const unsigned rows = y ? step.Advance() : 0;
        if (!y || rows) {
            src += std::size_t(rows) * draw.sourceStride;
            if (high) high += std::size_t(rows) * draw.image888.stride;
            row = Store_Hud_Image_Row(src, size, high, Store_Bytes);
        }
        batch.rows.push_back(row);
    }
}

static bool Queue_Surface_Image(Surface& dest, const Rect& target, const Surface& source,
    const Rect& samples, bool transparent, const SurfaceScale* scale)
{
    const auto rows = std::size_t((std::min)(target.Height, samples.Height));
    const auto words = rows * ((unsigned(samples.Width) + 1u) / 2u);
    if (batch.bytes.size() + words > UINT_MAX / sizeof(unsigned) ||
        batch.rows.size() + target.Height > UINT_MAX / sizeof(SpriteRasterRow)) return false;
    HudShapeDraw draw{target, nullptr, nullptr, source.Stride(), 0, 0,
        SceneRasterMode::HudImage, transparent ? 1u : 0u};
    auto command = Hud_Shape_Command(draw, 0, 0, 0);
    if (scale && scale->sourceWidth != scale->destWidth) {
        command.shadeOffset = scale->sourceWidth;
        command.paletteOffset = scale->destWidth;
        command.baseZ = int(scale->phase);
    }
    const unsigned size = Hud_Image_Row_Bytes(command);
    if (!size || size != 2u * samples.Width) return false;

    // Resolve the read only. Overlapping self-copies also sample the old
    // pixels before any destination write. The batch owns every clipped row.
    const SpriteLockScope suppress(&source);
    Materialize(&source, &samples, "SurfaceCopy.source");
    const auto* pixels = static_cast<const unsigned char*>(source.Lock(samples.Top_Left()));
    if (!pixels) return false;
    const auto high = Borrow_Picture_Colors(source, samples, pixels, draw.sourceStride);
    if (high.pixels && batch.bytes.size() + words + rows * samples.Width <= UINT_MAX / sizeof(unsigned))
        draw.image888 = high;
    if (!draw.image888.pixels && samples.Width == 1 && samples.Height == 1) {
        unsigned short color;
        std::memcpy(&color, pixels, sizeof(color));
        source.Unlock();
        return (transparent && !color) || Queue_Fill(dest, target, color, 0);
    }
    BatchAppend append;
    try {
        draw.pixels = pixels;
        command.firstRow = append.firstRow;
        if (scale) Append_Scaled_Rows(draw, scale->y, size);
        else Append_Hud_Shape_Rows(draw, Store_Bytes, [](auto row) { batch.rows.push_back(row); });
        batch.Queue({command, &dest, nullptr, 0, nullptr, 0, nullptr, 0});
        append.committed = true;
    } catch (const std::bad_alloc&) {
        // BatchAppend restores the packet before the regular blit retries.
    }
    source.Unlock();
    return append.committed;
}

bool Try_Queue_Surface_Copy(Surface& dest, const Rect& destClip, Rect target,
    const Surface& source, const Rect& sourceClip, Rect samples, bool transparent)
{
    if (!Can_Snapshot_Surface(dest, source) ||
        !XSurface::Clip_Software_Copy(target, destClip, dest.Get_Rect(), samples, sourceClip, source.Get_Rect()))
        return false;
    target += destClip.Top_Left();
    samples += sourceClip.Top_Left();
    if (&source == &dest && samples == target) return true;
    return Queue_Surface_Image(dest, target, source, samples, transparent, nullptr);
}

bool Try_Queue_Scaled_Copy(Surface& dest, const Rect& target, const Surface& source, const Rect& samples,
    const Rect& destRect, const Rect& sourceRect, Point2D skipped, bool transparent)
{
    if (!Can_Snapshot_Surface(dest, source) || !destRect.Is_Valid() || !sourceRect.Is_Valid() ||
        !Contains(dest.Get_Rect(), target) || !Contains(source.Get_Rect(), samples)) return false;
    const auto phase = std::uint64_t(skipped.X) * sourceRect.Width % destRect.Width;
    const SurfaceScale scale{unsigned(sourceRect.Width), unsigned(destRect.Width), unsigned(phase),
        {unsigned(sourceRect.Height), unsigned(destRect.Height), unsigned(skipped.Y)}};
    if (!scale.y.Fits(target.Height, samples.Height)) return false;
    return Queue_Surface_Image(dest, target, source, samples, transparent, &scale);
}
