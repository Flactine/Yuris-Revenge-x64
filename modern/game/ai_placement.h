// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include "coord.h"
#include "index.h"

namespace YR::AI {

// A single Where_To_Place_Building request owns its scores and cells until
// both placement passes finish. Never retain references to Base.InnerCells.
// Rank the active prefix once per request. Both passes can need the entire
// order and stop at the first legal site. Repeated minimum searches would
// rescan that prefix and a cross-request cache would need live coverage.
class PlacementRanking {
public:
    // The stock callbacks add the ordinal to a multiple of 1000. Prove
    // uniqueness on the actual keys, including custom callbacks and overflow.
    static constexpr int Limit = 1000;
    using Entry = IndexClass<int, Cell>::NodeElement;

    explicit PlacementRanking(int expected) : local(expected <= Limit) {}

    void Add_Index(int score, Cell cell)
    {
        if (local) {
            if (used < Limit && score % Limit == used) {
                entries[used++] = Entry(score, cell);
                return;
            }
            // An unexpected key can tie a previous or future one. Restore
            // insertion order for the original CRT sort without rescoring.
            // This copies the prefix at most once per request (<= 1000).
            for (int i = 0; i < used; ++i)
                fallback.Add_Index(entries[i].ID, entries[i].Data);
            local = false;
        }
        fallback.Add_Index(score, cell);
    }

    void Sort()
    {
        if (local) std::sort(entries, entries + used);
        else if (fallback.Count()) fallback.Fetch_By_Position(0); // trigger the original lazy sort
    }

    int Count() const { return local ? used : fallback.Count(); }
    Cell operator[](int i) const { return local ? entries[i].Data : fallback.Fetch_By_Position(i); }

private:
    Entry entries[Limit];
    IndexClass<int, Cell> fallback;
    int used = 0;
    bool local;
};

} // namespace YR::AI
