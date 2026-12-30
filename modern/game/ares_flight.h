// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "map.h"
#include <algorithm>
#include <vector>

namespace AresFlight {
// Emit each candidate cell once, with no temporary vector for a large spread.
template<class Visit>
bool AirburstCellsWhile(Cell center, double radius, Visit visit)
{
    if (!(radius >= 0)) return true;
    const int extent = int((std::min)(radius, double(MAP_CELL_W + MAP_CELL_H)));
    const int right = (std::min)(MAP_CELL_W - 1, center.X + extent);
    const int bottom = (std::min)(MAP_CELL_H - 1, center.Y + extent);
    for (int y = (std::max)(0, center.Y - extent); y <= bottom; ++y) {
        const int dy = y - center.Y;
        for (int x = (std::max)(0, center.X - extent); x <= right; ++x) {
            const int dx = x - center.X;
            if (dx * dx + dy * dy <= radius * radius && !visit(Cell(x, y))) return false;
        }
    }
    return true;
}

template<class Visit>
void AirburstCells(Cell center, double radius, Visit visit) {
    AirburstCellsWhile(center,radius,[&](Cell cell) { visit(cell); return true; });
}

// Each selection consumes one candidate. Random fallback cells are drawn
// lazily, so Cluster cannot force a large temporary allocation.
template<class Entry>
class CandidateList {
    static constexpr int Inline = 16;
    Entry local[Inline];
    std::vector<Entry> overflow;
    int count = 0;
    Entry& at(int i) { return i < Inline ? local[i] : overflow[i - Inline]; }
public:
    int Count() const { return count; }
    void Add(Entry target) {
        if (count < Inline) local[count] = target;
        else overflow.push_back(target);
        ++count;
    }
    Entry Get(int i) { return unsigned(i) < unsigned(count) ? at(i) : Entry(nullptr); }
    Entry Take(int i) {
        if (unsigned(i) >= unsigned(count)) return Entry(nullptr);
        auto picked = at(i);
        --count;
        at(i) = at(count);
        return picked;
    }
};
using Candidates = CandidateList<AbstractClass*>;
}
