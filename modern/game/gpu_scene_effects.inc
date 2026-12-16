// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside YR::Display by gpu_sprite_batch.cpp.

static bool Can_Queue_Effect(const Surface& dest)
{
    return batch.frameActive && Sprites_Enabled() && !batch.capturing && !batch.capturingTerrain &&
        &dest == CompositeSurface && DepthBuffer && AlphaBuffer && dest.Bytes_Per_Pixel() == 2 &&
        DSurface::RedLeft == 3 && DSurface::RedRight == 11 && DSurface::GreenLeft == 2 &&
        DSurface::GreenRight == 5 && DSurface::BlueLeft == 3 && DSurface::BlueRight == 0;
}

bool Try_Queue_Ripple(Surface& dest, const Rect& clip, Point2D center, int z,
    const Surface& mask, const RippleExtent& extent)
{
    if (!Can_Queue_Effect(dest) || clip.X < 0 || clip.Y != DepthBuffer->Get_Bounds().Y ||
        mask.Bytes_Per_Pixel() != 1 || mask.Stride() != 512) return false;
    if (!extent.reach) return true;
    const int w = extent.radiusX + 1, h = extent.radiusY + 1;
    Rect src(257 - w, 129 - h, 2 * w - 1, 2 * h - 1);
    Rect dst(center.X - extent.radiusX, center.Y - extent.radiusY, src.Width, src.Height);
    const auto bounds = mask.Get_Rect();
    if (!XSurface::Clip_Software_Copy(dst, clip, dest.Get_Rect(), src, bounds, bounds)) return true;
    const int y = clip.Y + dst.Y;
    auto* depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset(dst.Top_Left()));
    if (!depth || !dest.Can_Lock(clip.X + dst.X, y)) return false;
    const auto* quadrant = static_cast<const unsigned char*>(mask.Lock({256, 128}));
    if (!quadrant) return false;

    BatchAppend append;
    try {
        const auto start = batch.bytes.size();
        batch.bytes.resize(start + (w * h + 3) / 4);
        auto* data = reinterpret_cast<unsigned char*>(batch.bytes.data() + start);
        // A visible blast supplies one tight mirrored quadrant, at most 128
        // strided copies of 256 bytes. Keeping pointers into BlastSurfaces would
        // race shutdown and replay. Copying all four quadrants repeats the data.
        for (int v = 0; v < h; ++v) std::memcpy(data + v * w, quadrant + v * 512, w);
        const int height = (std::min)(dest.Get_Height() - y, dst.Height + extent.reach);
        const SpriteRasterCommand cmd{dst.X, y, clip.X + dst.Width, height, append.firstRow,
            unsigned(start * 4), unsigned(w | (h << 16)),
            static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(z) - dst.Y - 3),
            unsigned(src.X | (src.Y << 16)), SceneRasterMode::Ripple, 0};
        batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 0, dst.Height, unsigned(clip.X), unsigned(dst.Width)});
        batch.Queue({cmd, &dest, nullptr, 0, depth, int(DepthBuffer->Get_Buffer_Width()), nullptr, 0});
        append.committed = true;
    } catch (const std::bad_alloc&) {
        mask.Unlock();
        return false;
    }
    mask.Unlock();
    return true;
}

bool Try_Queue_Wave(Surface& dest, const Rect& clip, const Rect& tactical,
    const PolygonShapeStruct& shape, const Point2D& start, int z, unsigned kind,
    WaveParameters params, std::span<const short> phase)
{
    if (!Can_Queue_Effect(dest)) return false;
    // Coincident planar endpoints leave the previous vertices in place. An
    // empty shape draws nothing and must not force a CPU surface lock.
    if (shape.Count == 0) return true;
    constexpr int sonicMargin = 3;
    const bool sonic = kind == 0;
    if (sonic && (clip.Width <= 2 * sonicMargin || clip.Height <= 2 * sonicMargin)) return true;
    if (!shape.Vertices || shape.Count < 3 || shape.Count > 6 ||
        tactical.Y != DepthBuffer->Get_Bounds().Y) return false;
    const bool laser = params.strength >= 0;
    const int dx = params.originX - start.X;
    const int dy = params.originY - start.Y + tactical.Y;
    // One visit to the 4/6 existing vertices bounds both polygon edge chains.
    // Scanline descriptors replace any per-pixel CPU work or per-wave heap
    // allocation for up to 512 rows. A reversed chain has the same total rise.
    int rise = 0, left = shape.Vertices[0].X, right = left;
    int previous = shape.Vertices[shape.Count - 1].Y;
    for (int i = 0; i < shape.Count; ++i) {
        const auto& v = shape.Vertices[i];
        left = (std::min)(left, v.X);
        right = (std::max)(right, v.X);
        rise += (std::max)(0, v.Y - previous);
        previous = v.Y;
    }
    if (!rise) return true;
    Point2D local[512];
    std::unique_ptr<Point2D[]> large;
    if (rise > 512) {
        large.reset(new (std::nothrow) Point2D[rise]);
        if (!large) return false;
    }
    PolygonRasterStruct spans;
    spans.Points = large ? large.get() : local;
    Rasterize_Polygon(shape, spans);
    if (spans.Count <= 0) return true;

    const int first = dy + spans.BaseY;
    const int last = (std::min)(first + spans.Count - 1, clip.Y + clip.Height);
    const int stride = DepthBuffer->Get_Buffer_Width();
    const int width = (std::min)(dest.Get_Width(), stride);
    const int bottom = (std::min)(dest.Get_Height(), tactical.Y + DepthBuffer->Get_Buffer_Height());
    if (first >= bottom || last < tactical.Y || last < first) return true;
    const int startRow = (std::max)(first, tactical.Y);
    // Draw_Sonic reserves three sample pixels on every edge even when Z
    // wraps. The last drawable coordinate is inclusive, so subtract 1 + 3.
    int margin = sonicMargin, endMargin = 1 + sonicMargin;
    if (!sonic) {
        // Only magnetic and laser waves still change clipping at the ring seam.
        const auto firstZ = DepthBuffer->Get_Buffer_Offset({0, startRow - tactical.Y});
        if (!firstZ) return false;
        const bool wrapped = firstZ + sizeof(unsigned short) *
            (dest.Get_Width() + stride * (last - startRow + 1)) >= DepthBuffer->Get_Buffer_End();
        margin = wrapped ? 2 : laser ? 0 : 3;
        endMargin = margin ? margin : 1;
    }
    left = (std::max)({left + dx, clip.X + margin, 0});
    right = (std::min)({right + dx, clip.X + clip.Width - endMargin, width - 1});
    const int top = (std::max)(startRow, clip.Y + margin);
    const int end = (std::min)({last, clip.Y + clip.Height - endMargin, bottom - 1});
    if (left > right || top > end) return true;

    // Include all sampled neighbors in copy/materialization dependency checks.
    const int reach = laser ? 0 : kind == 3 ? 2 : 3;
    const int mx = params.dx * reach, my = params.dy * reach;
    const bool spill = left + mx < 0 || right + mx >= width;
    const int x = spill ? 0 : left + (std::min)(0, mx);
    const int y = (std::max)(tactical.Y, top + (std::min)(0, my) - int(spill && mx < 0));
    const int w = spill ? width : right + (std::max)(0, mx) + 1 - x;
    const int h = (std::min)(bottom, end + (std::max)(0, my) + 1 + int(spill && mx > 0)) - y;
    auto* depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y - tactical.Y}));
    if (!depth || !dest.Can_Lock(x, y)) return false;
    params.originX -= x;
    params.originY -= y;
    BatchAppend append;
    try {
        const unsigned offset = Store_Bytes(&params, sizeof(params));
        if (!laser) {
            const auto count = (std::min)(phase.size(), std::size_t(WaveRadii));
            Store_Bytes(phase.data(), unsigned(sizeof(short) * count));
            // Never read beyond the legacy sine table at the largest radii.
            if (count < WaveRadii) batch.bytes.resize((offset + sizeof(params) + WaveRadii * 2 + 3) / 4);
        }
        const SpriteRasterCommand command{x, y, w, h, append.firstRow, offset, unsigned(spill),
            static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(z) - y - 2), kind, SceneRasterMode::Wave, 0};
        batch.rows.resize(append.firstRow + h);
        // Only the clipped scanlines carry spans. Padding is sample-only.
        for (int row = top; row <= end; ++row) {
            const auto& span = spans.Points[row - first];
            const int a = (std::max)(left, span.X + dx);
            const int b = (std::min)(right, span.Y + dx);
            if (b < a) continue;
            auto& data = batch.rows[append.firstRow + row - y];
            data.firstColumn = a - x;
            data.pixelCount = b - a + 1;
        }
        batch.Queue({command, &dest, nullptr, 0, depth, stride, nullptr, 0});
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}
