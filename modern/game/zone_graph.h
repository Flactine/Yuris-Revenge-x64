// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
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

// The current map retains every live label until all movement classes have
// completed. Only the simulation owner exchanges storage, in MZONE order.
// No copying of a finished zone array or allocation on worker threads.
class PendingLabels {
    using Id = unsigned short;
    std::unique_ptr<Id[]> spare;
    unsigned capacity{};
public:
    Id* Prepare(unsigned count) noexcept {
        if (capacity < count) {
            auto* values = new (std::nothrow) Id[count];
            if (!values) return nullptr;
            spare.reset(values);
            capacity = count;
        }
        return spare.get();
    }

    void Commit(Id*& live, unsigned count) noexcept {
        auto* old = live;
        live = spare.release();
        spare.reset(old);
        capacity = old ? count : 0;
    }
};

class Components {
    using Id = unsigned short;
    std::vector<Id> terrain;
    std::vector<Link> previous, current;
    bool published = false;

    static Id Root(Id* parent, Id v) noexcept {
        while (parent[v] != v) {
            parent[v] = parent[parent[v]];
            v = parent[v];
        }
        return v;
    }
    static void Join(Id* parent, Link edge) noexcept {
        if (!parent[edge.a] || !parent[edge.b]) return;
        const Id a = Root(parent,edge.a), b = Root(parent,edge.b);
        if (a != b) parent[(std::max)(a,b)] = (std::min)(a,b);
    }
public:
    // Allocation belongs to the simulation owner, before dispatch. Prepared
    // phases operate on one exclusive Components and stable value inputs only.
    void PrepareBuild(int count) { terrain.resize(count); }

    template<class Allowed>
    void BuildPrepared(int count, Allowed allowed, const std::vector<Link>& edges) noexcept(noexcept(allowed(0))) {
        published = false;
        terrain[0] = 0;
        for (int i=1; i<count; ++i) terrain[i] = allowed(i) ? Id(i) : 0;
        for (auto edge : edges) Join(terrain.data(),edge);
        // Parents always point to a smaller ID. A single increasing pass
        // flattens the forest without a per-component stack.
        for (int i=1; i<count; ++i) terrain[i] = terrain[terrain[i]];
    }

    template<class Allowed>
    void Build(int count, Allowed allowed, const std::vector<Link>& edges) {
        PrepareBuild(count);
        BuildPrepared(count,allowed,edges);
    }

    void PreparePublish(std::size_t linkCount) { current.reserve(linkCount); }

    // PreparePublish(links.size()) is mandatory: push_back cannot allocate here.
    bool PublishPrepared(const std::vector<Link>& links, Id* output) noexcept {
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

    bool Publish(const std::vector<Link>& links, Id* output) {
        PreparePublish(links.size());
        return PublishPrepared(links,output);
    }
};
}
