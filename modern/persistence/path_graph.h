// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "persiststream.h"
#include "sun.h"
#include "zone.hh"
#include <iterator>
#include <new>

namespace NativeSave::PathGraph {

// Keep the original indices (including retired slots) and connection order.
// Re-flooding the same terrain can choose a different equal-cost A* route.
// Buffer small records so neither pass needs per-edge COM calls or a second
// traversal to size the image. Only the used words of the final block are sent.
class Writer {
    IStream *stream;
    unsigned short words[8192];
    unsigned used = 0;
public:
    explicit Writer(IStream *s) : stream(s) {}
    bool Flush() {
        if (!used) return true;
        const auto count = used;
        used = 0;
        return SUCCEEDED(Write_Exact(stream, &count, sizeof(count))) &&
            SUCCEEDED(Write_Exact(stream, words, count * sizeof(*words)));
    }
    bool Put(unsigned value) {
        if (used == std::size(words) && !Flush()) return false;
        words[used++] = static_cast<unsigned short>(value);
        return true;
    }
};

class Reader {
    IStream *stream;
    unsigned short words[8192];
    unsigned next = 0, count = 0;
public:
    explicit Reader(IStream *s) : stream(s) {}
    bool Get(unsigned &value) {
        if (next == count) {
            if (FAILED(Read_Exact(stream, &count, sizeof(count))) || !count || count > std::size(words) ||
                FAILED(Read_Exact(stream, words, count * sizeof(*words)))) return false;
            next = 0;
        }
        value = words[next++];
        return true;
    }
    bool Done() const { return next == count; }
};

// CellSubzoneStruct uses signed 16-bit indices. The high bit in an edge
// record is available for the cross-block penalty.
constexpr unsigned MaxNodes = 0x8000;
constexpr unsigned MaxEdges = 16 * MAP_CELL_TOTAL;
static_assert(SUBZONE_COUNT == 3 && MAP_TOTAL_REGIONS <= 65536);

template<class Grid>
bool Save(IStream *stream, const Grid &grid) {
    if (!grid.CellSubzones || grid.CellZoneCount <= 0 || grid.CellZoneCount > MAP_CELL_TOTAL ||
        FAILED(Write_Exact(stream, &grid.CellZoneCount, sizeof(int)))) return false;
    Writer out(stream);
    const auto &counts = grid.SubzoneTrackingEntryCount;
    for (int level = 0; level < SUBZONE_COUNT; ++level) {
        const int n = counts[level];
        if (n <= 0 || unsigned(n) > MaxNodes || n != grid.SubzoneTracking[level].Count() || !out.Put(n)) return false;
    }
    for (int i = 0; i < grid.CellZoneCount; ++i) {
        const auto &cell = grid.CellSubzones[i];
        for (int level = 0; level < SUBZONE_COUNT; ++level) {
            const int id = cell.SubzoneID[level];
            if (id < 0 || id >= counts[level] || !out.Put(id)) return false;
        }
        if (!out.Put(static_cast<unsigned short>(cell.ZoneID)) || !out.Put(cell.Height)) return false;
    }
    unsigned remaining = MaxEdges;
    for (int level = 0; level < SUBZONE_COUNT; ++level) {
        const int parents = level == SUBZONE_COARSE ? 1 : counts[level + 1];
        for (int j = 0; j < counts[level]; ++j) {
            const auto &node = grid.SubzoneTracking[level][j];
            const unsigned n = node.Connections.Count();
            if (node.ParentSubzoneID >= parents || unsigned(node.Passability) >= PASSABLE_COUNT ||
                unsigned(node.ThreatRegion) >= MAP_TOTAL_REGIONS || n > 65535 || n > remaining ||
                !out.Put(node.ParentSubzoneID) || !out.Put(node.Passability) ||
                !out.Put(node.ThreatRegion) || !out.Put(n)) return false;
            remaining -= n;
            for (unsigned k = 0; k < n; ++k) {
                const auto &edge = node.Connections[k];
                if (edge.SubzoneID < 0 || edge.SubzoneID >= counts[level] ||
                    !out.Put(edge.SubzoneID | (edge.IsCrossBlock ? 0x8000 : 0))) return false;
            }
        }
    }
    return out.Flush();
}

// Map.Load already allocated the cell table. The loading world owns partial
// vectors on failure. Only publish counts and reset Search after all levels pass.
template<class Grid>
bool Load(IStream *stream, Grid &grid) try {
    int cells;
    if (FAILED(Read_Exact(stream, &cells, sizeof(cells))) || cells <= 0 || cells > MAP_CELL_TOTAL ||
        cells != grid.CellZoneCount || !grid.CellSubzones) return false;
    Reader in(stream);
    unsigned counts[SUBZONE_COUNT];
    for (auto &count : counts)
        if (!in.Get(count) || !count || count > MaxNodes) return false;
    for (int i = 0; i < cells; ++i) {
        auto &cell = grid.CellSubzones[i];
        for (int level = 0; level < SUBZONE_COUNT; ++level) {
            unsigned id;
            if (!in.Get(id) || id >= counts[level]) return false;
            cell.SubzoneID[level] = static_cast<short>(id);
        }
        unsigned zone, height;
        if (!in.Get(zone) || !in.Get(height) || height > 255) return false;
        cell.ZoneID = static_cast<short>(zone);
        cell.Height = static_cast<unsigned char>(height);
        cell.Unused1 = 0;
    }
    unsigned remaining = MaxEdges;
    for (int level = 0; level < SUBZONE_COUNT; ++level) {
        auto &nodes = grid.SubzoneTracking[level];
        nodes.Clear();
        if (!nodes.Resize(counts[level])) return false;
        nodes.Set_Active(counts[level]);
        const unsigned parents = level == SUBZONE_COARSE ? 1 : counts[level + 1];
        for (unsigned j = 0; j < counts[level]; ++j) {
            unsigned parent, pass, region, n;
            if (!in.Get(parent) || parent >= parents || !in.Get(pass) || pass >= PASSABLE_COUNT ||
                !in.Get(region) || region >= MAP_TOTAL_REGIONS || !in.Get(n) || n > remaining) return false;
            remaining -= n;
            auto &node = nodes[j];
            node.ParentSubzoneID = static_cast<unsigned short>(parent);
            node.Passability = static_cast<PassabilityType>(pass);
            node.ThreatRegion = region;
            auto &edges = node.Connections;
            edges.Set_Growth_Step(16);
            if (n && !edges.Resize(n)) return false;
            edges.Set_Active(n);
            for (unsigned k = 0; k < n; ++k) {
                unsigned word;
                if (!in.Get(word) || (word & 0x7fff) >= counts[level]) return false;
                edges[k].SubzoneID = word & 0x7fff;
                edges[k].IsCrossBlock = (word & 0x8000) != 0;
            }
        }
    }
    if (!in.Done()) return false;
    for (int level = 0; level < SUBZONE_COUNT; ++level)
        grid.SubzoneTrackingEntryCount[level] = counts[level];
    return true;
} catch (const std::bad_alloc &) {
    return false;
}
}
