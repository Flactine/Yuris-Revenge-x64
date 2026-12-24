// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "map.h"
#include "game/engine_combat.h"
#include <algorithm>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Unsorted { extern Cell CellSpreadTable[]; }

namespace AreaDamage {
// No two cells in the map array are farther apart in the cell metric.
constexpr int MaxRadius = MAP_CELL_W + MAP_CELL_H / 2;
inline int Radius(float spread) {
    if (!(spread > 0)) return 0;
    return spread >= MaxRadius ? MaxRadius : static_cast<int>(spread + 0.99);
}

// max(|x|,|y|) + floor(min(|x|,|y|)/2) <= r. Subtract the previous
// row span to emit only the two short runs that belong to this ring.
constexpr int Width(int r, int y) {
    return (std::min)(r - y / 2, 2 * (r - y) + 1);
}

class Cells {
    Cell center;
    int radius;
    int index, end;
    int ring, y, x, outer, inner;
public:
    explicit Cells(Cell origin, int last, int first = 0)
        : center(origin), radius((std::min)(last, MaxRadius)),
          index(first <= 0 || first > 10 ? 0 : MapClass::RadiusCount[first - 1]),
          end(last < 0 || first > 10 ? 0 : MapClass::RadiusCount[(std::min)(10, last)]),
          ring((std::max)(11, first)), y(-ring), x(1), outer(0), inner(-1) {}

    bool Next(Cell& cell) {
        // Rings 0..10 preserve the native order. Ring 11 contains duplicate offsets.
        while (index < end) {
            cell = center + Unsorted::CellSpreadTable[index++];
            if (unsigned(cell.X) < MAP_CELL_W && unsigned(cell.Y) < MAP_CELL_H) return true;
        }
        while (ring <= radius) {
            if (x > outer) {
                if (y > ring) {
                    if (++ring > radius) return false;
                    y = -ring;
                }
                int ay = y < 0 ? -y : y;
                outer = Width(ring, ay);
                inner = ay == ring ? -1 : Width(ring - 1, ay);
                x = -outer;
                ++y;
            }
            if (x == -inner && inner >= 0) x = inner + 1;
            cell = Cell(center.X + x++, center.Y + y - 1);
            if (unsigned(cell.X) < MAP_CELL_W && unsigned(cell.Y) < MAP_CELL_H) return true;
        }
        return false;
    }
};

// Preserve encounter order even when a nearer footprint cell displaces a hit.
// Never iterate the hash table. Its pointer keys cannot affect simulation order.
struct Hit {
    ObjectClass* Target;
    int Distance;
    YR::Common::Combat::Engine::Identity identity;
    int carrier=-1; // A suspended target must still belong to this carrier at impact.
    ObjectClass* LiveTarget() const { return Target && identity.Matches(Target) ? Target : nullptr; }
};
class Hits {
    struct Candidate {
        int distance, index;
        bool operator<(const Candidate& b) const {
            return distance < b.distance || (distance == b.distance && index < b.index);
        }
    };
    struct Bucket {
        int first = -1;
        bool receivedPulse = false;
        int lastCurtain = -1;
        double weight = 0.;
        std::vector<Candidate> heap;
    };
    static constexpr int Inline = 12;
    Hit local[Inline];
    std::vector<Hit> extra;
    std::optional<std::unordered_map<ObjectClass*, Bucket>> limits;
    int count = 0;
public:
    int Count() const { return count; }
    Hit& operator[](int i) { return i < Inline ? local[i] : extra[i - Inline]; }
    // Only requested blasts. A nearer cell can evict a previous candidate,
    // so sum the retained footprint once after collection in encounter order.
    // Reuse the pulse/cap buckets, never scan the map or a building's foundation.
    void MergeBuildings(int range,double edge) {
        for (int i=0;i<count;++i) {
            auto& hit=(*this)[i];
            if (!hit.Target || hit.Distance>range || hit.Target->Fetch_RTTI()!=RTTI_BUILDING) continue;
            if (!limits) limits.emplace();
            auto& bucket=(*limits)[hit.Target];
            const double part=range ? 1.-(1.-edge)*hit.Distance/range : 1.;
            if (part>0.) bucket.weight+=part;
            if (bucket.first<0) bucket.first=i;
            if (bucket.lastCurtain>=0) bucket.lastCurtain=bucket.first;
            if (bucket.first!=i) hit.Target=nullptr;
        }
    }
    int MergedDamage(ObjectClass* target,int base) const {
        if (!base || !limits) return base;
        const auto it=limits->find(target);
        if (it==limits->end()) return base;
        const double total=base*it->second.weight;
        if (total>=INT32_MAX) return INT32_MAX;
        if (total<=INT32_MIN) return INT32_MIN;
        const int rounded=int(total);
        return rounded ? rounded : base>0 ? 1 : -1;
    }
    // Called only for EMP warheads, after range and footprint filtering.
    // Reuse the cap table when available, including for multi-cell structures.
    bool FirstPulse(ObjectClass* target, int limit) {
        if (limit == 1) return true;
        if (!limits) limits.emplace();
        auto& flag = (*limits)[target].receivedPulse;
        if (flag) return false;
        flag = true;
        return true;
    }
    bool LastCurtain(ObjectClass* target, int index) const {
        if (!limits) return false;
        auto it = limits->find(target);
        return it != limits->end() && it->second.lastCurtain == index;
    }
    void Add(ObjectClass* target, int distance, int limit, bool curtain = false, int carrier = -1) {
        if (!limit) return;
        if (limit > 0) {
            if (!limits) limits.emplace();
            auto& bucket = (*limits)[target];
            if (limit == 1) {
                if (bucket.first >= 0) {
                    auto& previous = (*this)[bucket.first];
                    if (previous.Distance <= distance) return;
                    previous.Target = nullptr;
                }
                bucket.first = count;
            } else {
                auto& heap = bucket.heap;
                if (heap.size() == unsigned(limit)) {
                    if (heap.front().distance <= distance) return;
                    (*this)[heap.front().index].Target = nullptr;
                    std::pop_heap(heap.begin(), heap.end());
                    heap.pop_back();
                }
                heap.push_back({distance, count});
                std::push_heap(heap.begin(), heap.end());
            }
        }
        // Evictions replace a more distant hit with a later, closer one.
        // Remember the last accepted in-range hit, so all damage precedes protection.
        if (curtain) {
            if (!limits) limits.emplace();
            (*limits)[target].lastCurtain = count;
        }
        Hit hit{target, distance, YR::Common::Combat::Engine::Identity(target), carrier};
        if (count < Inline) local[count] = hit;
        else extra.push_back(hit);
        ++count;
    }
};
}
