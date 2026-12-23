// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include "map_limits.h"
#include <bit>
#include <cstdint>
#include <cstring>

namespace ShroudChanges {
inline constexpr int Pitch = MapLimits::Pitch;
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
    static constexpr unsigned Words = 2 * Pitch * Pitch / 64;
    static constexpr unsigned Blocks = (Words + 63) / 64;
    static constexpr unsigned Roots = (Blocks + 63) / 64;
    Word bits[Words]{};
    Word blocks[Blocks]{};
    Word roots[Roots]{};

    void Set(unsigned key) {
        const unsigned word = key >> 6, block = word >> 6;
        bits[word] |= Word{1} << (key & 63);
        blocks[block] |= Word{1} << (word & 63);
        roots[block >> 6] |= Word{1} << (block & 63);
    }
    bool Has(unsigned key) const { return (bits[key >> 6] >> (key & 63)) & 1; }

    template<class Visit>
    void Drain(Visit visit) {
        for (unsigned r = 0; r < Roots; ++r) {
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

// A fully mapped 3x3 has both shadow frames equal to -1. Cache only this
// positive result, never a frontier, a hole or an InvalidCell lookup.
// Per-block stamps avoid a full clear on every frame or map reset.
struct OpenSight {
    struct Block {
        std::uint64_t bits;
        int frame;
        unsigned generation;
    };
    static constexpr int Stride = Pitch / 64;
    Block rows[Pitch * Stride]{};
    unsigned generation = 1;

    void Reset() {
        if (++generation == 0) {
            std::memset(rows, 0, sizeof rows);
            generation = 1;
        }
    }
    template<class Cell>
    void ForgetAround(Cell c) {
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch) { Reset(); return; }
        // Evict at most two whole words per affected row, including at x=63/64.
        const int left = c.X == 0 ? 0 : (c.X - 1) >> 6;
        const int right = c.X == Pitch - 1 ? Stride - 1 : (c.X + 1) >> 6;
        auto clear = [&](int y) {
            rows[y * Stride + left].bits = rows[y * Stride + right].bits = 0;
        };
        if (c.Y) clear(c.Y - 1);
        clear(c.Y);
        if (c.Y < Pitch - 1) clear(c.Y + 1);
    }
    template<class Cell>
    bool Known(Cell c, int frame) const {
        if (unsigned(c.X - 1) >= Pitch - 2 || unsigned(c.Y - 1) >= Pitch - 2) return false;
        const auto& b = rows[c.Y * Stride + (c.X >> 6)];
        return b.frame == frame && b.generation == generation && ((b.bits >> (c.X & 63)) & 1);
    }
    template<class Map, class Cell, class Tile>
    bool FullyMapped(Map& map, Cell c, const Tile* center, int frame) {
        if (unsigned(c.X - 1) >= Pitch - 2 || unsigned(c.Y - 1) >= Pitch - 2) return false;
        const auto* p = &map.Array[c.Y * Pitch + c.X];
        if (!center || p[0] != center || !center->IsMapped || !center->IsFogMapped) return false;
        if (Known(c, frame)) return true;
        const auto open = [](const auto* t) { return t && t->IsMapped && t->IsFogMapped; };
        if (!(open(p[-Pitch - 1]) && open(p[-Pitch]) && open(p[1 - Pitch]) && open(p[-1]) &&
              open(p[1]) && open(p[Pitch - 1]) && open(p[Pitch]) && open(p[Pitch + 1]))) return false;
        auto& b = rows[c.Y * Stride + (c.X >> 6)];
        if (b.frame != frame || b.generation != generation) b = {0, frame, generation};
        b.bits |= std::uint64_t{1} << (c.X & 63);
        return true;
    }
};

struct State {
    OpenSight open;
    Mask valid, pending, shadow;
    bool ready = false;

    static unsigned Key(int x, int y) { return (x + y) * Pitch + x; }
    void Invalidate() { open.Reset(); ready = false; }
    // Action 51 rewrites mapped bits even without a shroud counter crossing.
    // The map diamond and pending counter transitions are still valid.
    void Reshroud() {
        open.Reset();
        if (ready) shadow = valid;
    }
    void BeginMap() {
        open.Reset();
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
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch) { Invalidate(); return; }
        pending.Set(Key(c.X,c.Y));
    }
    template<class Cell>
    void Changed(Cell c) {
        open.ForgetAround(c);
        if (!ready) return;
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch) { Invalidate(); return; }
        // The lookup at a map edge shares InvalidCell with other edges.
        const unsigned key = Key(c.X,c.Y);
        if (!valid.Has(key)) { Invalidate(); return; }
        for (int y = c.Y - 1; y <= c.Y + 1; ++y)
            for (int x = c.X - 1; x <= c.X + 1; ++x)
                if (unsigned(x) < Pitch && unsigned(y) < Pitch) shadow.Set(Key(x,y));
    }
    template<class Visit>
    void ForEach(Mask& dirty, Visit visit) {
        dirty.Drain([&](unsigned k) {
            if (valid.Has(k)) visit(int(k % Pitch), int(k / Pitch) - int(k % Pitch));
        });
    }
};
inline State state;
}
