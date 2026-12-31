// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstring>

namespace YR::Display {
// Only the draw thread mutates display layers. A remove + add can leave the
// count unchanged while moving every saved slot.
inline thread_local unsigned displayLayerRevision = 0;

template<int Layers, int Capacity = 2048>
class ForegroundSlots {
    int indices[Capacity];
    int ends[Layers + 1]{};
    int counts[Layers]{};
    int used = 0;
    const unsigned revision = displayLayerRevision;

public:
    int Add(int slot) noexcept
    {
        const int ordinal = used < Capacity ? used : -1;
        if (used < Capacity) indices[used] = slot;
        if (used <= Capacity) ++used;
        return ordinal;
    }

    int Ordinal(int layer, int cursor) const noexcept { return ends[layer] + cursor; }
    int StoredBefore(int layer) const noexcept { return ends[layer] < Capacity ? ends[layer] : Capacity; }

    void Finish(int layer, int count) noexcept
    {
        ends[layer + 1] = used;
        counts[layer] = count;
    }

    // On overflow the native walk still visits the accepted prefix in
    // order. Retain its original identities without moving or searching it.
    int Recover(int layer, int slot, int count, int& cursor) const noexcept
    {
        if (used <= Capacity || displayLayerRevision != revision || count != counts[layer]) return -1;
        const int ordinal = Ordinal(layer, cursor);
        if (ordinal >= Capacity || ordinal >= ends[layer + 1] || indices[ordinal] != slot) return -1;
        ++cursor;
        return ordinal;
    }

    // Fall back to the original walk for crowd scenes or changed layers.
    const int* Get(int layer, int& count) const noexcept
    {
        if (used > Capacity || displayLayerRevision != revision || count != counts[layer]) return nullptr;
        count = ends[layer + 1] - ends[layer];
        return indices + ends[layer];
    }
};

constexpr bool FrameInView(int x, int y, int width, int height, int viewWidth, int viewHeight) noexcept
{
    return width > 0 && height > 0 && x < viewWidth && y < viewHeight && x > -width && y > -height;
}

// Only inside the normal world pass. SHP calls also require an opt-in from
// the owner, since the same blitter handles cached terrain, HUD and shadows.
struct ShroudCullScope {
    inline static thread_local bool world = false;
    inline static thread_local bool sprite = false;
    bool& flag;
    bool previous;
    ShroudCullScope(bool& value, bool enabled) noexcept : flag(value), previous(value) { flag = enabled; }
    ~ShroudCullScope() { flag = previous; }
};

// Physical tiles are anchored to the first captured batch, not the current
// scroll position. A single nonzero sample anywhere keeps the entire tile.
struct BlackTile {
    static constexpr int Size = 32;
    signed char black = -1;
    void Invalidate() noexcept { black = -1; }

    bool Test(const unsigned short* base, unsigned size, unsigned pitch, unsigned anchor,
              unsigned x, unsigned y, unsigned width, unsigned height) noexcept
    {
        if (black >= 0) return black != 0;
        static constexpr unsigned short zero[Size]{};
        unsigned offset = (anchor + y * pitch + x) % size;
        for (unsigned row = 0; row < height; ++row) {
            const unsigned first = width < size - offset ? width : size - offset;
            if (std::memcmp(base + offset, zero, first * sizeof(*base)) ||
                (first < width && std::memcmp(base, zero, (width - first) * sizeof(*base)))) {
                black = 0;
                return false;
            }
            offset += pitch;
            if (offset >= size) offset -= size;
        }
        black = 1;
        return true;
    }
};
} // namespace YR::Display
