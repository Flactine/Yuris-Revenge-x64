// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include "map_limits.h"
#include <bit>
#include <cstdint>
#include <cstring>
#include "ecs/fog_candidates.h"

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

    // One bit per X on diagonal D=X+Y. A complete 3x3 occupies five
    // diagonals. Never wrap a bit across the last word of a diagonal.
    Word Interior(unsigned w) const noexcept {
        constexpr unsigned stride = Pitch / 64;
        if (w < 2 * stride || w >= Words - 2 * stride) return 0;
        const auto west = [&](unsigned i) {
            return (bits[i] << 1) | (i % stride ? bits[i-1] >> 63 : 0);
        };
        const auto east = [&](unsigned i) {
            return (bits[i] >> 1) | ((i+1) % stride ? bits[i+1] << 63 : 0);
        };
        return bits[w] & west(w) & east(w) &
            west(w-2*stride) & west(w-stride) & bits[w-stride] &
            bits[w+stride] & east(w+stride) & east(w+2*stride);
    }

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
    static_assert(Mask::Words==YR::ECS::FogCandidates::Words);
    OpenSight open;
    YR::ECS::FogCandidates fog;
    const void* fogArray = nullptr;
    std::vector<unsigned> fogKeys;
    Mask valid, pending, shadow;
    bool ready = false;

    static unsigned Key(int x, int y) { return (x + y) * Pitch + x; }
    // Bulk/native writers that cannot report each mapped/visible/pending change must
    // invalidate before writing. Next Encroach initializes via the iterator.
    void InvalidateFogCandidates() noexcept { fog.Invalidate(); }
    void Invalidate() { open.Reset(); ready = false; fog.Invalidate(); }
    // Action 51 rewrites mapped bits even without a shroud counter crossing.
    // The map diamond and pending counter transitions are still valid.
    void Reshroud() {
        open.Reset();
        fog.Invalidate();
        if (ready) shadow = valid;
    }
    // Reuse the current map membership on a real, local satellite reveal.
    // An unchanged, fully exposed neighbourhood has both frame numbers -1.
    // Keep existing damage and pending gap changes. Subsequent native writes
    // continue to mark their neighbourhood in the same sparse index.
    struct RevealCursor {
        unsigned word = Mask::Words;
        Mask::Word interior{};
    };
    void BeginReveal() noexcept {
        open.Reset();
        fog.Invalidate();
    }
    template<class Map, class Tile>
    void Revealed(Map& map, const Tile& tile, RevealCursor& cursor, bool fogEnabled) noexcept {
        if (!ready) return;
        const auto c = tile.CellID;
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch ||
            map.Array[c.X + c.Y * Pitch] != &tile || !valid.Has(Key(c.X,c.Y))) {
            Invalidate();
            return;
        }
        const unsigned k = Key(c.X, c.Y);
        if (tile.IsToShroud) pending.Set(k);
        if (cursor.word != k / 64) {
            cursor.word = k / 64;
            cursor.interior = valid.Interior(cursor.word);
        }
        if (!(cursor.interior & (Mask::Word{1} << (k % 64))) ||
            tile.ShadowFrame != -1 || (fogEnabled && tile.FogFrame != -1))
            shadow.Set(k);
    }
    void BeginMap() {
        open.Reset();
        fog.Invalidate();
        std::memset(&valid, 0, sizeof valid);
        std::memset(&pending, 0, sizeof pending);
        std::memset(&shadow, 0, sizeof shadow);
        ready = true;
    }
    template<class Tile>
    static unsigned FogFlags(const Tile& tile) noexcept {
        return unsigned(tile.IsFogMapped) | (unsigned(tile.IsFogVisible) << 1) | (unsigned(tile.IsToFog) << 2);
    }
    // Called only on the existing first native iteration after invalidation.
    template<class Map, class Tile>
    void IncludeFog(Map& map, const Tile& tile) noexcept {
        const auto c = tile.CellID;
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch ||
            map.Array[c.X + c.Y * Pitch] != &tile || !valid.Has(Key(c.X, c.Y))) {
            Invalidate();
            return;
        }
        fog.Set(Key(c.X, c.Y), FogFlags(tile));
    }
    template<class Map, class Cell>
    void FogChanged(Map& map, Cell c) noexcept {
        if (!fog.ready || fogArray != static_cast<const void*>(&map.Array)) return;
        if (!ready) { fog.Invalidate(); return; }
        if (unsigned(c.X) >= Pitch || unsigned(c.Y) >= Pitch) return;
        const unsigned key = Key(c.X, c.Y);
        if (!valid.Has(key)) return;
        const auto* tile = map.Array[c.X + c.Y * Pitch];
        if (!tile || tile->CellID.X != c.X || tile->CellID.Y != c.Y) { Invalidate(); return; }
        fog.Set(key, FogFlags(*tile));
    }
    // Select before committing any native state. A false result asks the
    // caller to use the native walk and fill the index during that walk.
    template<class Map, class Tile, class Dispatch>
    bool GatherFog(Map& map, bool grow, std::vector<Tile*>& output, Dispatch dispatch) {
        output.clear();
        if (!ready) return false;
        const auto owner = static_cast<const void*>(&map.Array);
        try {
            if (fogArray != owner || !fog.ready) {
                fog.Begin();
                fogArray = owner;
                return false;
            }
            fog.Select(grow, fogKeys, [&](unsigned word) { return valid.bits[word]; }, dispatch);
            output.reserve(fogKeys.size());
            for (unsigned key : fogKeys) {
                const int x = key % Pitch, y = int(key / Pitch) - x;
                auto* tile = unsigned(y) < Pitch ? map.Array[x + y * Pitch] : nullptr;
                if (!tile || tile->CellID.X != x || tile->CellID.Y != y) {
                    Invalidate();
                    output.clear();
                    return false;
                }
                output.push_back(tile);
            }
            return true;
        } catch (const std::bad_alloc&) {
            fog.Invalidate();
            output.clear();
            return false;
        }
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
