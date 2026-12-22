// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace YR::Navigation {
// Persistent state is derived, never serialized. An assignment to a physical
// cell or to its terrain zone invalidates the base, a deck toggle does not.
#ifdef YR_PATH_BENCHMARK
inline bool reference = false;
inline unsigned rebuilds = 0, reuses = 0, publications = 0;
#endif
inline bool terrainValid = false;
inline void InvalidateTerrain() noexcept { terrainValid = false; }

struct Link {
    unsigned short a, b;
    bool operator==(const Link&) const = default;
};

class Components {
    using Id = unsigned short;
    std::vector<Id> terrain;
    std::vector<Link> previous, current;
    bool published = false;

    static Id Root(Id* parent, Id v) {
        while (parent[v] != v) {
            parent[v] = parent[parent[v]];
            v = parent[v];
        }
        return v;
    }
    static void Join(Id* parent, Link edge) {
        if (!parent[edge.a] || !parent[edge.b]) return;
        const Id a = Root(parent,edge.a), b = Root(parent,edge.b);
        if (a != b) parent[(std::max)(a,b)] = (std::min)(a,b);
    }
public:
    template<class Allowed>
    void Build(int count, Allowed allowed, const std::vector<Link>& edges) {
        published = false;
        terrain.resize(count);
        terrain[0] = 0;
        for (int i=1; i<count; ++i) terrain[i] = allowed(i) ? Id(i) : 0;
        for (auto edge : edges) Join(terrain.data(),edge);
        // Parents always point to a smaller ID. A single increasing pass
        // flattens the forest without a per-component stack.
        for (int i=1; i<count; ++i) terrain[i] = terrain[terrain[i]];
    }

    bool Publish(const std::vector<Link>& links, Id* output) {
        current.clear();
        for (auto edge : links) {
            const auto a = terrain[edge.a], b = terrain[edge.b];
            if (a && b && a != b) current.push_back({a,b});
        }
        if (published && current == previous) return false;
        previous.swap(current);
        std::copy(terrain.begin(),terrain.end(),output);
        for (auto edge : previous) Join(output,edge);
        // Original DFS labels components from 2 in first-zone order.
        // Each non-root already refers to a labelled predecessor.
        unsigned next = 2;
        output[0] = 1;
        for (int i=1; i<int(terrain.size()); ++i) {
            const Id parent = output[i];
            output[i] = parent == i ? Id(next++) : output[parent];
        }
        output[0] = 0xffff;
        published = true;
        return true;
    }
};
}
