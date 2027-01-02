// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "raster_bins.h"
#include <algorithm>
#include <cstdint>
#include <new>

namespace YR::Display {

// One bit per native 16x8 bin. The existing pass walk records only commands
// with inter-pixel dependencies. Preserve *both* the sampled and written
// areas of a split effect, including a Warp read that wraps to the next row.
class MotionBarriers final {
    using Word = std::uint64_t;
    using Box = RasterBins::Footprint;
    std::vector<Word> rows;
    unsigned width{}, height{}, stride{}, left{};
    static constexpr unsigned MaxWords = 32768;

    template<class Test>
    bool Visit(Box box, Test test) const noexcept
    {
        if (box.left >= box.right || box.top >= box.bottom) return false;
        const auto first = box.left / 64u, last = (box.right - 1u) / 64u;
        for (unsigned i = first; i <= last; ++i) {
            Word bits = ~Word(0);
            if (i == first) bits &= ~Word(0) << (box.left & 63u);
            if (i == last) bits &= ~Word(0) >> ((0u - box.right) & 63u);
            for (unsigned y = box.top; y < box.bottom; ++y)
                if (test(y * stride + i, bits)) return true;
        }
        return false;
    }

    bool Mark(Box box) noexcept
    {
        const auto visits = Work(box);
        if (visits > left) return false;
        left -= visits;
        Visit(box, [&](unsigned i, Word bits) { rows[i] |= bits; return false; });
        return true;
    }

public:
    static unsigned Work(Box box) noexcept
    {
        return ((box.right - 1u) / 64u - box.left / 64u + 1u) * (box.bottom - box.top);
    }
    bool Empty() const noexcept { return rows.empty(); }
    void Reset(unsigned w, unsigned h) noexcept
    {
        rows.clear();
        width = w;
        height = h;
        stride = (w + 1023u) / 1024u;
        left = MaxWords;
    }

    // Called after validation, at the actual split. Wave and Ripple clamp
    // reads to their command. Chrono uses a separate frozen surface. Ordered
    // RLE only aliases its own visible writes and its private crop scratch.
    bool Add(const SpriteRasterCommand& c) noexcept
    {
        if (!width || !height || width > 16384 || height > 16384 ||
            c.x < 0 || c.y < 0 || c.width <= 0 || c.height <= 0 ||
            unsigned(c.x) + unsigned(c.width) > width ||
            unsigned(c.y) + unsigned(c.height) > height) return false;
        if (rows.empty()) {
            try {
                rows.resize(stride * ((height + 7) / 8));
            } catch (const std::bad_alloc&) { return false; }
        }
        // Of() intentionally hides ordered draws from the parallel lists.
        auto box = Box::Rectangle(c.x, c.y, c.x + c.width, c.y + c.height);
        if (Is_Warp(c.mode)) {
            const auto right = unsigned(c.x + c.width) + 3u;
            box.right = std::uint16_t(((std::min)(right, width) + 15u) / 16u);
            if (right > width) {
                const auto extra = (right - 1u) / width;
                const auto bottom = (std::min)(height, unsigned(c.y+c.height) + extra);
                if (unsigned(c.y + 1) < bottom && !Mark({0, std::uint16_t((c.y+1)/8),
                        1, std::uint16_t((bottom+7u)/8u)})) return false;
            }
        }
        return Mark(box);
    }

    bool Touches(Box box) const noexcept
    {
        return !rows.empty() && Visit(box, [&](unsigned i, Word bits) {
            return i >= rows.size() || (rows[i] & bits) != 0;
        });
    }
};

// A projection is overwritten when the native atlas changes windows. A
// later motion sample needs only palette indices, never the projection's
// internal Z. Keep the union of validated crops for each referenced slot.
// The final resident window needs no extra storage or transfer.
class MotionProjections final {
    struct Crop { unsigned left{256}, top{256}, right{}, bottom{}, window{}; };
    std::vector<Crop> bounds;
    unsigned switches{};
    std::uint64_t captures{};
public:
    // Low 16 bits of rowsWindow hold the row count, high 16 the first
    // outgoing window in which this immutable slot was actually referenced.
    struct Descriptor { unsigned source, pitch, rowsWindow, start; };
    static_assert(sizeof(Descriptor) == 16);
    static constexpr unsigned MaxSlots = 4096, MaxBytes = 8u << 20, MaxSwitches = 64;
    std::vector<Descriptor> packed;
    unsigned words{}, resident{}, count{};

    bool Begin(std::size_t n) noexcept
    {
        words = switches = count = resident = 0;
        captures = 0;
        bounds.clear();
        packed.clear();
        if (n > MaxSlots) return false;
        try {
            bounds.resize(n);
            packed.resize(n);
        } catch (const std::bad_alloc&) { return false; }
        return true;
    }

    void Include(const SpriteRasterCommand& c) noexcept
    {
        // The command has already passed slot and crop validation.
        if (c.voxelSlot >= bounds.size()) return;
        auto& b = bounds[c.voxelSlot];
        if (!b.right) b.window = switches;
        const auto r = c.mode == SceneRasterMode::ShadowSprite ? ((c.tint >> 25) & 3u) : 0u;
        b.left = (std::min)(b.left, c.voxelX - (std::min)(c.voxelX, r));
        b.top = (std::min)(b.top, c.voxelY - (std::min)(c.voxelY, r));
        b.right = (std::min)(256u, (std::max)(b.right, c.voxelX + unsigned(c.width) + r));
        b.bottom = (std::min)(256u, (std::max)(b.bottom, c.voxelY + unsigned(c.height) + r));
    }
    void Switch(unsigned first, unsigned n) noexcept
    {
        ++switches;
        resident = first;
        count = n;
    }
    bool Keeps(unsigned window) const noexcept
    {
        return window < MaxSwitches && (captures & (std::uint64_t{1} << window));
    }
    bool Finish() noexcept
    {
        if (!switches) return true;
        if (switches > MaxSwitches || !count || resident + count > bounds.size()) return false;
        // One short prefix over projection slots, once per split publication.
        // A pitch of zero marks an unused or still resident slot.
        for (unsigned i = 0; i < bounds.size(); ++i) {
            const auto& b = bounds[i];
            if (i - resident < count || !b.right) continue;
            const unsigned x = b.left & ~3u;
            const unsigned pitch = (b.right - x + 3u) / 4u, h = b.bottom - b.top;
            if (b.window >= switches) return false;
            captures |= std::uint64_t{1} << b.window;
            packed[i] = {b.top * 256u + x, pitch, h | (b.window << 16), words};
            words += pitch * h;
            if (words > MaxBytes / 4u) return false;
        }
        return true;
    }
};
} // namespace YR::Display
