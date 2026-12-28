// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../map_limits.h"
#include "../../../include/yr_cell_shadow.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>

namespace YR::ECS {
// Full rebuilds only. Map::Iterate already emits contiguous runs of X on
// diagonals D = X + Y. Preserve that order in a byte per cell. A worker
// reads five adjacent runs and writes only the centre run's interior.
// The native lookup owns edges, holes and any InvalidCell side effects.
class ShroudFrames {
    static constexpr int Pitch = MapLimits::Pitch;
    static constexpr int Capacity = Pitch * Pitch;
    static constexpr int Diagonals = Pitch * 2;
    enum : unsigned char { Mapped = 1, Visible = 2, FogMapped = 4, FogVisible = 8 };
    struct Row { int left, right, offset; };
    struct Range { int left, right; };
    struct Pair { signed char shadow, fog; };
    struct Storage {
        Row rows[Diagonals];
        unsigned char flags[Capacity];
        Range interior[Diagonals];
        Pair frames[Capacity];
    };
    std::unique_ptr<Storage> data;
    int first{}, last{}, count{};
    bool collecting{}, prepared{}, withFog{};

    template<unsigned M, unsigned V>
    static signed char Frame(unsigned center, unsigned ne, unsigned e, unsigned se, unsigned s,
        unsigned sw, unsigned w, unsigned nw, unsigned n) noexcept
    {
        if (!(center & M)) return (center & V) ? -1 : -2;
        const unsigned mask = unsigned(!(ne & M)) | (!(e & M) << 1) | (!(se & M) << 2) | (!(s & M) << 3) |
            (!(sw & M) << 4) | (!(w & M) << 5) | (!(nw & M) << 6) | (!(n & M) << 7);
        return CellShadow::Frames[mask];
    }
    static void Compute(const Row* rows, const unsigned char* flags, Range* ranges, Pair* frames,
        int diagonal, bool fog) noexcept
    {
        const Row* d = rows + diagonal;
        // All nine lookups must lie in their own run. Offsets are integer
        // indices, never pointers before the beginning of the allocation.
        int left = (std::max)(d->left + 1, d[-2].left + 1);
        left = (std::max)(left, d[-1].left + 1);
        left = (std::max)(left, d[1].left);
        left = (std::max)(left, d[2].left - 1);
        int right = (std::min)(d->right - 1, d[-2].right + 1);
        right = (std::min)(right, d[-1].right);
        right = (std::min)(right, d[1].right - 1);
        right = (std::min)(right, d[2].right - 1);
        ranges[diagonal] = {left, right};
        for (int x = left; x < right; ++x) {
            const int center = d->offset + x;
            const int above = d[-1].offset + x, below = d[1].offset + x;
            const auto c = flags[center], ne = flags[center + 1], sw = flags[center - 1];
            const auto n = flags[above], w = flags[above - 1], e = flags[below + 1], s = flags[below];
            const auto nw = flags[d[-2].offset + x - 1], se = flags[d[2].offset + x + 1];
            frames[center].shadow = Frame<Mapped, Visible>(c, ne, e, se, s, sw, w, nw, n);
            if (fog) frames[center].fog = Frame<FogMapped, FogVisible>(c, ne, e, se, s, sw, w, nw, n);
        }
    }
public:
    // Reuse storage after a rebuild. Only populated rows and computed
    // interior intervals can be read, so no whole-map clear is needed.
    bool Begin() noexcept
    {
        if (!data) data.reset(new (std::nothrow) Storage);
        first = last = -1;
        count = 0;
        prepared = false;
        collecting = bool(data);
        return collecting;
    }
    void Cancel() noexcept { collecting = prepared = false; }
    bool Add(int x, int y, bool mapped, bool visible, bool fogMapped, bool fogVisible) noexcept
    {
        if (!collecting) return false;
        if (unsigned(x) >= Pitch || unsigned(y) >= Pitch || count == Capacity) {
            Cancel();
            return false;
        }
        const int d = x + y;
        auto& row = data->rows[d];
        if (!count || d == last + 1) {
            if (!count) first = d;
            row = {x, x, count - x};
            last = d;
        } else if (d != last || x != row.right) {
            Cancel();
            return false;
        }
        ++row.right;
        data->flags[count++] = static_cast<unsigned char>(unsigned(mapped) | (visible << 1) |
            (fogMapped << 2) | (fogVisible << 3));
        return true;
    }
    template<class Dispatch>
    bool Prepare(bool fog, Dispatch&& dispatch) noexcept
    {
        if (!collecting || last - first < 4) { Cancel(); return false; }
        collecting = false;
        const auto* rows = data->rows;
        const auto* flags = data->flags;
        auto* ranges = data->interior;
        auto* frames = data->frames;
        const int base = first + 2;
        const auto n = unsigned(last - first - 3);
        // Aim for at least 4 KiB of packed input per range. The drain is
        // synchronous and shares the existing simulation pool and limit.
        const unsigned grain = 1 + (4096u * unsigned(last - first + 1) - 1) / unsigned(count);
        dispatch(n, grain, [=](unsigned start, unsigned end) noexcept {
            for (auto i = start; i < end; ++i) Compute(rows, flags, ranges, frames, base + int(i), fog);
        });
        withFog = fog;
        prepared = true;
        return true;
    }
    bool Read(int x, int y, bool fog, char& shadow, char& fogFrame) const noexcept
    {
        if (!prepared || fog != withFog || unsigned(x) >= Pitch || unsigned(y) >= Pitch) return false;
        const int d = x + y;
        if (d < first + 2 || d > last - 2) return false;
        const auto r = data->interior[d];
        if (x < r.left || x >= r.right) return false;
        const auto& result = data->frames[data->rows[d].offset + x];
        shadow = result.shadow;
        if (fog) fogFrame = result.fog;
        return true;
    }
};
}
