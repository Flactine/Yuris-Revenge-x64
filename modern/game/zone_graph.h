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

// Merge input collection and change detection. The map still restores its
// adjacency suffix on every reset. The labels need work only if the ordered
// stream changed, or if this is the first publication of new terrain.
class ConnectionPass {
    std::vector<Link>& records;
    std::size_t filled=0;
    bool same;
public:
    ConnectionPass(std::vector<Link>& storage,bool reuse) : records(storage),same(reuse) {}
    void Add(Link value) {
        if (filled==records.size()) {
            records.push_back(value);
            same=false;
        } else if (records[filled]!=value) {
            records[filled]=value;
            same=false;
        }
        ++filled;
    }
    bool Changed() noexcept {
        if (filled!=records.size()) {
            records.resize(filled);
            same=false;
        }
        return !same;
    }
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

    // Filter dynamic links once on the owner. A bridge joining two already
    // connected zones, or water that this movement cannot enter, has no job.
    bool Stage(const std::vector<Link>& links) {
        current.clear();
        for (auto edge : links) {
            const auto a=terrain[edge.a], b=terrain[edge.b];
            if (a && b && a!=b) current.push_back({a,b});
        }
        return !published || current!=previous;
    }
    void Compute(Id* output) const noexcept {
        std::copy(terrain.begin(),terrain.end(),output);
        for (auto edge : current) Join(output,edge);
        // Original DFS labels components from 2 in first-zone order.
        // Each non-root already refers to a labelled predecessor.
        unsigned next = 2;
        output[0] = 1;
        for (int i=1; i<int(terrain.size()); ++i) {
            const Id parent = output[i];
            output[i] = parent == i ? Id(next++) : output[parent];
        }
        output[0] = 0xffff;
    }
    void Commit() noexcept {
        previous.swap(current);
        published=true;
    }
    bool Publish(const std::vector<Link>& links,Id* output) {
        if (!Stage(links)) return false;
        Compute(output);
        Commit();
        return true;
    }
};

// A frame-local plan in native movement order. Only modes with changed
// effective links borrow a spare array. A worker sees just a const component
// and its exclusive scratch buffer, never an owner of live labels.
template<unsigned Modes>
class LabelBatch {
    using Id=unsigned short;
    struct Job {
        const Components* source;
        Id* scratch;
        unsigned mode;
    };
    Job jobs[Modes];
    unsigned size=0;
public:
    unsigned Count() const noexcept { return size; }
    unsigned Mode(unsigned job) const noexcept { return jobs[job].mode; }
    template<class Buffer>
    void Prepare(Components (&components)[Modes],Buffer (&pending)[Modes],
        Id* const (&live)[Modes],unsigned count,const std::vector<Link>& links) {
        size=0;
        for (unsigned m=0;m<Modes;++m) {
            if (!components[m].Stage(links)) continue;
            auto* scratch=pending[m].Prepare(count);
            if (!scratch && !live[m]) throw std::bad_alloc{};
            jobs[size++]={&components[m],scratch,m};
        }
    }
    void Compute(unsigned begin,unsigned end) const noexcept {
        for (unsigned i=begin;i<end;++i) {
            const auto& job=jobs[i];
            if (job.scratch) job.source->Compute(job.scratch);
        }
    }
    template<class Buffer>
    void Commit(Components (&components)[Modes],Buffer (&pending)[Modes],
        Id* (&live)[Modes],unsigned count) noexcept {
        for (unsigned i=0;i<size;++i) {
            const auto& job=jobs[i];
            const unsigned m=job.mode;
            if (job.scratch) pending[m].Commit(live[m],count);
            else job.source->Compute(live[m]); // low-memory fallback on owner
            components[m].Commit();
        }
        size=0;
    }
};
}
