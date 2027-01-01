// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

namespace YR::ECS {

// A set bit rules out a native layer slot. Only the live prefix and
// padding to its next complete word are initialized. Keep that padding zero.
class LayerMask {
    using Word = std::uint64_t;
    static constexpr Word Bit(int i) noexcept { return Word{1} << (i % Bits); }
public:
    static constexpr int Bits = 64, Capacity = 65536;
    void Clear(int count) noexcept { std::memset(words, 0, ((count + Bits - 1) / Bits) * sizeof(Word)); }
    void Exclude(int i) noexcept { words[i / Bits] |= Bit(i); }
    void Include(int i) noexcept { words[i / Bits] &= ~Bit(i); }
    // Exclude a consumed interval without visiting the layer's objects.
    void ExcludeRange(int first, int end) noexcept
    {
        if (first >= end) return;
        const int a = first / Bits, b = (end - 1) / Bits;
        const Word left = ~(Bit(first) - 1);
        const Word right = ~Word{} >> (Bits - 1 - (end - 1) % Bits);
        if (a == b) words[a] |= left & right;
        else {
            words[a] |= left;
            if (b > a + 1) std::memset(words + a + 1, 0xff, (b - a - 1) * sizeof(Word));
            words[b] |= right;
        }
    }
    bool Excluded(int i) const noexcept { return (words[i / Bits] & Bit(i)) != 0; }

    int Next(int i, int count) const noexcept
    {
        if (unsigned(i) >= unsigned(count) || !Excluded(i)) return i;
        Word available = ~words[i / Bits] & ~(Bit(i) - 1);
        i -= i % Bits;
        while (!available) {
            i += Bits;
            if (i >= count) return count;
            available = ~words[i / Bits];
        }
        return i + std::countr_zero(available);
    }

    int Previous(int i, int count) const noexcept
    {
        if (unsigned(i) >= unsigned(count) || !Excluded(i)) return i;
        Word available = ~words[i / Bits] & (Bit(i) | (Bit(i) - 1));
        i -= i % Bits;
        while (!available) {
            if (!i) return -1;
            i -= Bits;
            available = ~words[i / Bits];
        }
        return i + Bits - 1 - std::countl_zero(available);
    }

    void SwapAdjacent(int i) noexcept
    {
        if (Excluded(i) != Excluded(i + 1)) {
            words[i / Bits] ^= Bit(i);
            words[(i + 1) / Bits] ^= Bit(i + 1);
        }
    }

    // Same shift as DynamicVector. A newly inserted slot needs live
    // classification and is always clear, including at word boundaries.
    void Insert(int i, int count) noexcept
    {
        const int first = i / Bits;
        if (count % Bits == 0) words[count / Bits] = 0;
        for (int k = count / Bits; k > first; --k)
            words[k] = (words[k] << 1) | (words[k - 1] >> 63);
        const Word lower = Bit(i) - 1;
        words[first] = (words[first] & lower) | ((words[first] & ~lower) << 1);
    }

    void Erase(int i, int count) noexcept
    {
        const int first = i / Bits, last = (count - 1) / Bits;
        const Word lower = Bit(i) - 1;
        words[first] = (words[first] & lower) | ((words[first] >> 1) & ~lower);
        for (int k = first; k < last; ++k) {
            words[k] |= words[k + 1] << 63;
            words[k + 1] >>= 1;
        }
    }
private:
    Word words[Capacity / Bits];
};

} // namespace YR::ECS
