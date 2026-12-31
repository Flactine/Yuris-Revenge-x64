// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the scene queue's SpriteDetail namespace.

struct ColorRows {
    unsigned short* pixels{};
    int pitch{}; // words

    unsigned short* At(Point2D p) const { return pixels + std::size_t(p.Y) * pitch + p.X; }

    void Copy(const Rect& area, ColorRows source, Point2D from) const
    {
        if (!area.Is_Valid()) return;
        if (surfaceWork) surfaceWork->blit.Add(area.Width, area.Height);
        const auto* src = source.At(from);
        auto* dst = At(area.Top_Left());
        const bool packed = pitch == area.Width && source.pitch == pitch;
        const auto bytes = area.Width * sizeof(*dst) * (packed ? area.Height : 1);
        for (int y = 0; y < (packed ? 1 : area.Height); ++y)
            std::memcpy(dst + std::size_t(y) * pitch, src + std::size_t(y) * source.pitch, bytes);
    }
};

// Even an incremental submit may need ALL pixels (new device, missed revision
// or no scroll scratch). Mirror one circular array to expose a linear DX11
// window at every offset. Only the tactical rectangle needs both aliases.
struct ColorWindow {
    static constexpr int Margin = 64;
    std::unique_ptr<unsigned short[]> storage;
    std::size_t period{}, origin{};
    int pitch{};
    Rect world{0, 0, 0, 0};
    bool active{};
    bool refreshBorder{};

    ColorRows Rows() const { return {storage.get() + origin, pitch}; }

    bool Seed(int width, int height, const Rect& mapped, ColorRows source, Point2D from)
    {
        // Padding separates the incoming edges from every old row, even
        // for diagonal pans across the seam. Allocation failure keeps the blit.
        const int stride = (std::max)(width, mapped.Width + Margin);
        const auto count = std::size_t(stride) * (height + Margin);
        if (count != period) {
            auto* next = new (std::nothrow) unsigned short[2 * count];
            if (!next) return false;
            storage.reset(next);
            period = count;
        }
        origin = 0;
        pitch = stride;
        world = mapped;
        Store(world, source, from);
        return true;
    }

    // Duplicate only new strips and bounded CPU edits. At most one row
    // straddles the seam. Each other row has a contiguous mirror.
    void Store(const Rect& area, ColorRows source, Point2D from)
    {
        if (surfaceWork) surfaceWork->blit.Add(area.Width, 2 * area.Height);
        const auto* input = source.At(from);
        const auto width = std::size_t(area.Width);
        auto index = std::size_t(Rows().At(area.Top_Left()) - storage.get());
        for (int y = 0; y < area.Height; ++y, index += pitch) {
            const auto* line = input + std::size_t(y) * source.pitch;
            std::memcpy(storage.get() + index, line, width * sizeof(*line));
            if (index >= period) {
                std::memcpy(storage.get() + (index - period), line, width * sizeof(*line));
            } else {
                const auto first = (std::min)(width, period - index);
                std::memcpy(storage.get() + index + period, line, first * sizeof(*line));
                if (first < width) std::memcpy(storage.get(), line + first, (width - first) * sizeof(*line));
            }
        }
    }

    void Pan(Point2D delta)
    {
        const auto previous = Rows();
        auto next = std::ptrdiff_t(origin) - std::ptrdiff_t(delta.Y) * pitch - delta.X;
        if (next < 0) next += std::ptrdiff_t(period);
        else if (std::size_t(next) >= period) next -= std::ptrdiff_t(period);
        origin = std::size_t(next);
        refreshBorder = true;
        // Exposed strips retain the old composite at the same logical
        // coordinates. The new origin already addresses the entire overlap.
        Outside_View(world, world + delta, [&](const Rect& r) { Store(r, previous, r.Top_Left()); });
    }

    Rgb565FrameView Input(Rgb565FrameView frame, ScenePlaneRect damage)
    {
        if (!active) return frame;
        const auto rows = Rows();
        // A pan changes where the border fits. Static frames only need
        // subsequent sidebar edits, including those after publication.
        const auto area = refreshBorder ? Rect(0, 0, int(frame.width), int(frame.height)) : Color_Rect(damage);
        // Read only the current locked presentation frame. No address
        // from a previous window surface survives its Unlock.
        Outside_View(area, world, [&](const Rect& r) {
            if (surfaceWork) surfaceWork->blit.Add(r.Width, r.Height);
            const auto* input = static_cast<const unsigned char*>(frame.pixels);
            for (int y = r.Y; y < r.Y + r.Height; ++y)
                std::memcpy(rows.At({r.X, y}), input + y * frame.pitch + 2 * r.X, 2 * r.Width);
        });
        refreshBorder = false;
        frame.pixels = rows.pixels;
        frame.pitch = std::size_t(pitch) * sizeof(unsigned short);
        return frame;
    }

    void Restore(ColorRows dest)
    {
        if (active) dest.Copy(world, Rows(), world.Top_Left());
        active = false;
    }
};

// Like ReplayTarget::pixels, native memory addresses remain stable through
// Unlock and retire before destruction. Until publication the old screen is
// readable. The new tile sees the pan immediately, the composite after copy.
struct DeferredTerrainColor {
    ColorRows prior, tile, composite;
    Rect view{0, 0, 0, 0};
    Point2D delta{0, 0};
    Rect edit{0, 0, 0, 0};
    bool copied{};
    std::uint64_t occupied{};
    Rect edits[64];

    // Disjoint power-of-two cells. A point visits exactly one cell. A
    // larger access visits only its intersecting pieces, at most 8 by 8.
    template<class Visit>
    void Cells(const Rect& area, Visit visit) const
    {
        const auto sx = std::bit_width((unsigned(view.Width) - 1) >> 3);
        const auto sy = std::bit_width((unsigned(view.Height) - 1) >> 3);
        const int right = area.X + area.Width, bottom = area.Y + area.Height;
        for (int y = area.Y; y < bottom;) {
            const int row = (y - view.Y) >> sy;
            const int endY = (std::min)(bottom, view.Y + ((row + 1) << sy));
            for (int x = area.X; x < right;) {
                const int col = (x - view.X) >> sx;
                const int endX = (std::min)(right, view.X + ((col + 1) << sx));
                visit(col + 8 * row, Rect(x, y, endX - x, endY - y));
                x = endX;
            }
            y = endY;
        }
    }

    explicit operator bool() const { return prior.pixels != nullptr; }

    void Read(ColorRows dest, const Rect& area, Point2D shift) const
    {
        const Rect translated = Intersect(area, view + shift);
        if (translated.Is_Valid()) dest.Copy(translated, prior, translated.Top_Left() - shift);
        Outside_View(area, translated, [&](const Rect& r) { dest.Copy(r, prior, r.Top_Left()); });
    }

    // A scoped read must not consume the retained mapping. Before the
    // background copy the two roles still have different coordinates.
    void Inspect(bool isTile, const Rect& area) const
    {
        if (!isTile && !copied) {
            composite.Copy(area, prior, area.Top_Left());
            return;
        }
        const auto dest = isTile ? tile : composite;
        if (!occupied || !edit.Is_Overlapping(area)) return Read(dest, area, delta);
        Cells(area, [&](int slot, const Rect& part) {
            if (!(occupied & (std::uint64_t{1} << slot))) return Read(dest, part, delta);
            Outside_View(part, edits[slot], [&](const Rect& r) { Read(dest, r, delta); });
            if (!isTile) {
                const auto written = Intersect(part, edits[slot]);
                if (written.Is_Valid()) composite.Copy(written, tile, written.Top_Left());
            }
        });
    }

    // Initialize only the growth of each edited cell. The union is just
    // a damage bound, never a request to copy or upload its interior.
    void Edit(const Rect& area)
    {
        auto bounds = Color_Box(edit);
        bounds.Include(Color_Box(area));
        edit = Color_Rect(bounds);
        Cells(area, [&](int slot, const Rect& part) {
            const auto bit = std::uint64_t{1} << slot;
            auto& current = edits[slot];
            if (!(occupied & bit)) {
                Read(tile, part, delta);
                current = part;
                occupied |= bit;
            } else {
                auto box = Color_Box(current);
                box.Include(Color_Box(part));
                const auto expanded = Color_Rect(box);
                Outside_View(expanded, current, [&](const Rect& r) { Read(tile, r, delta); });
                current = expanded;
            }
        });
    }

    void Restore()
    {
        if (!*this) return;
        Inspect(true, view);
        if (copied) composite.Copy(view, tile, view.Top_Left());
        else composite.Copy(view, prior, view.Top_Left());
        Discard();
    }

    // On a world change the old mapping has no destination. In particular
    // it must not reconstruct the last view on top of a loading page.
    void Discard() noexcept
    {
        prior = tile = composite = {};
        occupied = 0;
        edit = {0, 0, 0, 0};
    }
};
