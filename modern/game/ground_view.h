// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ecs/world_lifetime.h"
#include <bit>
#include <cstdint>
#include <cstring>

namespace YR::Display {

// A spatial query cached in draw order. A set bit certifies that this slot
// was already cleared and is outside the padded world rectangle. Unclassified
// slots always draw normally. Neither object addresses nor layer pointers live
// in this index. The single-pass ground sort need not produce a sorted array.
class GroundView {
    using Word = std::uint64_t;
    static constexpr int Bits = 64;
    static constexpr int Capacity = 65536;
    static constexpr int Margin = 8 * 256; // Eight cells of camera travel.
    Word outside[Capacity / Bits]{};
    std::uint64_t lifetime{};
    int size = 0;
    bool populated = false;
    int left = 0, top = 0, right = 0, bottom = 0;

    static constexpr Word Bit(int i) noexcept { return Word{1} << (i % Bits); }

public:
    static constexpr int Minimum = 256;
    void Reset() noexcept { size = 0; }
    bool Matches(int count) const noexcept { return count == size; }
    bool Active() const noexcept { return size != 0; }
    bool Populated() const noexcept { return Active() && populated; }

    // Refill lazily in the normal draw walk. A camera jump, load or lost
    // correspondence never needs an extra walk through the object list.
    bool Begin(int count, int x, int y, int width, int height) noexcept
    {
        if (count < Minimum || count > Capacity || width <= 0 || height <= 0) {
            Reset();
            return false;
        }
        // Pixel-to-world rounding may vary by a few leptons during a pan.
        // Containment is sufficient for correctness. Refresh on a substantial
        // shrink as well to avoid keeping a large candidate set after zoom.
        const auto current = ECS::WorldLifetime();
        if (lifetime == current && size == count && x >= left && y >= top && x + width <= right && y + height <= bottom &&
            right - left <= width + 3 * Margin && bottom - top <= height + 3 * Margin) return false;
        lifetime = current;
        size = count;
        populated = false;
        left = x - Margin;
        top = y - Margin;
        right = x + width + Margin;
        bottom = y + height + Margin;
        std::memset(outside, 0, ((size + Bits - 1) / Bits) * sizeof(Word));
        return true;
    }

    bool Contains(int x, int y) const noexcept
    {
        return x >= left && x < right && y >= top && y < bottom;
    }

    // PositionCoord writes dispatch through ObjectClass::Set_Coord. Only
    // entry from outside can stale an exclusion, even for teleportation.
    void Move(int x, int y, int newX, int newY) noexcept
    {
        if (Populated() && !Contains(x, y) && Contains(newX, newY)) Reset();
    }

    void Exclude(int i) noexcept
    {
        outside[i / Bits] |= Bit(i);
        populated = true;
    }

    int Next(int i) const noexcept
    {
        if (i >= size || !(outside[i / Bits] & Bit(i))) return i;
        Word available = ~outside[i / Bits] & ~(Bit(i) - 1);
        i -= i % Bits;
        while (!available) {
            i += Bits;
            if (i >= size) return size;
            available = ~outside[i / Bits];
        }
        return i + std::countr_zero(available);
    }

    void SwapAdjacent(int i) noexcept
    {
        const bool a = (outside[i / Bits] & Bit(i)) != 0;
        const bool b = (outside[(i + 1) / Bits] & Bit(i + 1)) != 0;
        if (a != b) {
            outside[i / Bits] ^= Bit(i);
            outside[(i + 1) / Bits] ^= Bit(i + 1);
        }
    }

    // Follow the existing vector shifts one machine word at a time. Keep
    // unused high bits zero so Next stops at the end of a partial word.
    void Insert(int i, int oldSize) noexcept
    {
        if (!Active()) return;
        if (oldSize != size || size == Capacity || i < 0 || i > size) return Reset();
        const int first = i / Bits;
        if (size % Bits == 0) outside[size / Bits] = 0;
        if (!populated) { ++size; return; }
        for (int k = size / Bits; k > first; --k)
            outside[k] = (outside[k] << 1) | (outside[k - 1] >> 63);
        const Word lower = Bit(i) - 1;
        outside[first] = (outside[first] & lower) | ((outside[first] & ~lower) << 1);
        ++size;
    }

    void Erase(int i, int oldSize) noexcept
    {
        if (!Active()) return;
        if (oldSize != size || i < 0 || i >= size) return Reset();
        if (!populated) { --size; return; }
        const int first = i / Bits, last = (size - 1) / Bits;
        const Word lower = Bit(i) - 1;
        outside[first] = (outside[first] & lower) | ((outside[first] >> 1) & ~lower);
        for (int k = first; k < last; ++k) {
            outside[k] |= outside[k + 1] << 63;
            outside[k + 1] >>= 1;
        }
        --size;
    }
};

inline thread_local GroundView groundView;
} // namespace YR::Display
