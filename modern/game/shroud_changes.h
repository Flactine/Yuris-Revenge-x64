// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include <bit>
#include <cstdint>
#include <cstring>

namespace ShroudChanges {
// Match MapClass::operator[]'s linear index, including row crossings.
// The slow path also updates InvalidCell.CellID for absent/invalid cells.
template<int Pitch, int Total, class Map, class Cell>
inline auto& ShadowTile(Map& map, const Cell& cell)
{
    const int slot = cell.X + cell.Y * Pitch;
    if (unsigned(slot) < Total) {
        if (auto* tile = map.Array[slot]) return *tile;
    }
    return map[cell];
}

// MapClass::Iterate visits increasing (X+Y, X). Keys are coordinates,
// never pointers. Each phase consumes new marks ahead of the cursor and
// leaves marks behind it for the next tick, just like the original sweep.
struct Mask {
    using Word = std::uint64_t;
    Word bits[8192]{};
    Word blocks[128]{};
    Word roots[2]{};

    void Set(unsigned key) {
        const unsigned word = key >> 6, block = word >> 6;
        bits[word] |= Word{1} << (key & 63);
        blocks[block] |= Word{1} << (word & 63);
        roots[block >> 6] |= Word{1} << (block & 63);
    }
    bool Has(unsigned key) const { return (bits[key >> 6] >> (key & 63)) & 1; }

    template<class Visit>
    void Drain(Visit visit) {
        for (unsigned r = 0; r < 2; ++r) {
            Word available = roots[r];
            while (available) {
                unsigned b = r * 64 + std::countr_zero(available);
                Word words = blocks[b];
                while (words) {
                    unsigned w = b * 64 + std::countr_zero(words);
                    Word cells = bits[w];
                    while (cells) {
                        unsigned i = std::countr_zero(cells);
                        bits[w] &= ~(Word{1} << i);
                        visit(w * 64 + i);
                        cells = bits[w] & ~(~Word{0} >> (63 - i));
                    }
                    if (!bits[w]) blocks[b] &= ~(Word{1} << (w & 63));
                    words = blocks[b] & ~(~Word{0} >> (63 - (w & 63)));
                }
                if (!blocks[b]) roots[r] &= ~(Word{1} << (b & 63));
                available = roots[r] & ~(~Word{0} >> (63 - (b & 63)));
            }
        }
    }
};

struct State {
    Mask valid, pending, shadow;
    bool ready = false;

    static unsigned Key(int x, int y) { return (x + y) * 512 + x; }
    void Invalidate() { ready = false; }
    // Action 51 rewrites mapped bits even without a shroud counter crossing.
    // The map diamond and pending counter transitions are still valid.
    void Reshroud() {
        if (ready) shadow = valid;
    }
    void BeginMap() {
        std::memset(&valid, 0, sizeof valid);
        std::memset(&pending, 0, sizeof pending);
        std::memset(&shadow, 0, sizeof shadow);
        ready = true;
    }
    void Include(int x, int y, bool toShroud) {
        auto k = Key(x,y);
        valid.Set(k);
        shadow.Set(k);
        if (toShroud) pending.Set(k);
    }
    template<class Cell>
    void Pending(Cell c) {
        if (!ready) return;
        if (unsigned(c.X) >= 512 || unsigned(c.Y) >= 512) { Invalidate(); return; }
        pending.Set(Key(c.X,c.Y));
    }
    template<class Cell>
    void Changed(Cell c) {
        if (!ready) return;
        if (unsigned(c.X) >= 512 || unsigned(c.Y) >= 512) { Invalidate(); return; }
        // The lookup at a map edge shares InvalidCell with other edges.
        const unsigned key = Key(c.X,c.Y);
        if (!valid.Has(key)) { Invalidate(); return; }
        for (int y = c.Y - 1; y <= c.Y + 1; ++y)
            for (int x = c.X - 1; x <= c.X + 1; ++x)
                if (unsigned(x) < 512 && unsigned(y) < 512) shadow.Set(Key(x,y));
    }
    template<class Visit>
    void ForEach(Mask& dirty, Visit visit) {
        dirty.Drain([&](unsigned k) {
            if (valid.Has(k)) visit(int(k & 511), int(k >> 9) - int(k & 511));
        });
    }
};
inline State state;
}
