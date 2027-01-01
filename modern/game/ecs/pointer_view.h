// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>

namespace YR::ECS {
// An inverse ray is evaluated on demand, never retained between mouse events.
// Samples, surfaces and the result are values. Only the producer knows the
// tactical matrix, map storage and bridge neighbourhood.
struct PointerRay {
    struct Sample { int x, y; };
    struct Tile {
        int x, y;
        bool operator==(const Tile&) const noexcept = default;
    };
    struct Surface {
        int elevation{};             // height in projected pixels
        int exitX{}, exitY{};         // priority exit at a bridge approach
    };
    struct Result {
        Sample ground{};
        Tile at{};
        unsigned cells{}, samples{};
    };

    // Signed integer division in the original projection truncates towards
    // zero. In particular, the zero tile covers [-unit+1, unit-1].
    template<int unit> static constexpr int Down(int coordinate) noexcept
    {
        const int q = coordinate / unit;
        return coordinate - q * unit + (q > 0 ? 0 : unit - 1);
    }

    template<int unit, int pixels, int levels, class Project, class Read>
    static Result Trace(Project project, Read read)
    {
        static_assert(unit > 0 && pixels > 0 && levels > 0);
        const auto tile = [](Sample p) { return Tile{p.x / unit, p.y / unit}; };
        Result out;
        const auto sample = [&](int at) { ++out.samples; return project(at); };
        out.ground = sample(0);
        out.at = tile(out.ground);
        int d = levels * (pixels / 2);
        auto here = sample(d);
        for (;;) {
            const Tile cell = tile(here);
            ++out.cells;
            const auto surface = read(cell);
            if (surface.exitX || surface.exitY || d <= surface.elevation) {
                out.at = {cell.x + surface.exitX, cell.y + surface.exitY};
                break;
            }
            // Both components of the inverse projection are monotone on a
            // vertical ray. Each cell covers one contiguous interval. Guess
            // its lower edge, but prove both sides with the native matrix:
            // 8.5334f, signs and rounding can move even a one-pixel sliver.
            const int margin = (std::min)(Down<unit>(here.x), Down<unit>(here.y));
            int hi = d, lo = 0;
            Sample below{};
            const int guess = (std::max)(1, d - margin * pixels / unit);
            const auto split = [&](int at) {
                const auto p = sample(at);
                if (tile(p) == cell) hi = at;
                else { lo = at; below = p; }
            };
            if (guess < hi) split(guess);
            // Probe the other side, allowing a one-pixel correction.
            for (int i = 0; i < 2 && hi > lo + 1; ++i) split(lo ? lo + 1 : hi - 1);
            while (hi > lo + 1) split(lo + (hi - lo) / 2);
            if (hi <= surface.elevation) {
                out.at = cell;
                break;
            }
            if (!lo) break;
            d = lo;
            here = below;
        }
        return out;
    }
};

// The same inclusive local rectangle drives outline submission, the
// "would this box select anything?" query and final dispatch.
struct PointerBox {
    int x, y, width, height;
    static constexpr PointerBox Between(int x1, int y1, int x2, int y2) noexcept
    {
        const int left = (std::min)(x1, x2), top = (std::min)(y1, y2);
        return {left, top, (std::max)(x1, x2) - left + 1, (std::max)(y1, y2) - top + 1};
    }
};

// One pair of masks per consecutive group of hits. Each bit represents a
// 64-pixel band of absolute projected coordinates, modulo 32. Aliasing can
// only retain an extra group. Detached entries can safely leave bits set.
// No pointer, ordering change, frame clear, allocation or removal pass.
struct PointerBands {
    static constexpr int stride = 32, limit = 8192;
    struct Mask {
        std::uint32_t x{}, y{};
        static constexpr std::uint32_t Bit(unsigned pixel) noexcept
        {
            return std::uint32_t{1} << ((pixel >> 6) & 31);
        }
        static constexpr std::uint32_t Range(unsigned start, unsigned length) noexcept
        {
            if (length >= 2048) return ~std::uint32_t{};
            if (!length) return 0;
            const auto last = ((start & 63) + length - 1) >> 6;
            // An unaligned interval shorter than 2048 can still touch
            // all 32 bands, including a wrap back into the first one.
            if (last >= 31) return ~std::uint32_t{};
            return std::rotl(~std::uint32_t{} >> (31 - last), int((start >> 6) & 31));
        }
        static constexpr Mask Around(int px, int py) noexcept
        {
            return {Range(unsigned(px) - 14, 29), Range(unsigned(py) - 19, 39)};
        }
        static constexpr Mask Box(int originX, int originY, PointerBox rect) noexcept
        {
            return {Range(unsigned(originX) + rect.x, rect.width),
                Range(unsigned(originY) + rect.y, rect.height)};
        }
    };
    Mask masks[limit / stride]{};
    int count{};
    void Reset(bool enabled) noexcept { count = enabled ? 0 : -1; }
    void Add(int index, int x, int y) noexcept
    {
        if (index != count) { count = -1; return; }
        ++count;
        if (index >= limit) return;
        auto& row = masks[index / stride];
        if (!(index % stride)) row = {};
        row.x |= Mask::Bit(x);
        row.y |= Mask::Bit(y);
    }
    // Called only at a group boundary. Oversized lists keep their native
    // tail. A mismatched prefix is always read in full.
    int Reject(int index, int live, Mask area) const noexcept
    {
        if (index >= limit || count != live) return 0;
        const auto& row = masks[index / stride];
        return (row.x & area.x) && (row.y & area.y) ? 0 : (std::min)(live - index, stride);
    }
};

// A rendered object may have several occurrences. A small, conservative
// identity filter avoids a second full pass over the inactive bank during
// Detach. The bits are never dereferenced or used to grant object access.
struct PointerIdentities {
    using Bands = PointerBands;
    std::uint64_t groups[Bands::limit / Bands::stride]{};
    static constexpr std::uint64_t Bit(std::uintptr_t key) noexcept
    {
        return std::uint64_t{1} << (((key >> 4) ^ (key >> 11)) & 63);
    }
    void Add(int index, std::uintptr_t key) noexcept
    {
        if (index >= Bands::limit) return;
        auto& group = groups[index / Bands::stride];
        if (!(index % Bands::stride)) group = 0;
        group |= Bit(key);
    }
    bool Possible(int index, std::uint64_t bit) const noexcept
    {
        return index >= Bands::limit || (groups[index / Bands::stride] & bit);
    }
};

// Same truncated ellipse as the classic pointer test. Reject distant
// coordinates before multiplying, even when an old pixel is far off screen.
constexpr unsigned PointerDistance(int x, int y, int px, int py) noexcept
{
    const auto dx = std::int64_t(x) - px, dy = std::int64_t(y) - py;
    if (dx < -14 || dx > 14 || dy < -19 || dy > 19) return 200;
    return unsigned(dx * dx + (dy * dy) / 2);
}
} // namespace YR::ECS
