// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once

// CPU-15 experiment. Only cpu15_check.cpp instantiates this code.
// One synchronous group of already selected ground destinations with a
// common source, movement class and bans. No bridges, Foot or house threat.
#include "cpu_pair.h"
#include "astar.h"
#include "mouse.h"
#include <algorithm>
#include <bit>
#include <climits>
#include <float.h>
#include <span>

namespace YR::Tests::WalkBatch {

struct Snapshot {
    // One direct-mapped row per slot. IDs can collide, so match both the
    // generation and the complete ID. Eviction only causes a serial retry.
    static constexpr unsigned Slots = 4096, Limit = 32768;
    struct Row { unsigned stamp; int id; unsigned short first, count; };
    struct Edge {
        unsigned short SubzoneID, ParentSubzoneID;
        unsigned char terrain;
        bool IsCrossBlock;
    };
    Row rows[SUBZONE_COUNT][Slots]{};
    Edge edges[Limit];
    unsigned stamp = 0, used = 0;
    int pass[PASSABLE_COUNT];

    void Begin(MZoneType zone)
    {
        used = 0;
        if (++stamp == 0) {
            // Once per 2^32 batches, invalidate retained keys before reuse.
            for (auto& level : rows) std::fill_n(level, Slots, Row{});
            stamp = 1;
        }
        std::copy_n(MZonePassability[zone], PASSABLE_COUNT, pass);
    }
};

// Seed searches are real work on the owner. Record only the ordered
// connections it actually inspects. No extra pass over the graph or rows.
// Commit the key after the final edge, including empty rows.
struct Capture {
    Snapshot& data;
    unsigned limit;
    Snapshot::Row* pending = nullptr;
    unsigned remaining = 0;

    auto const& Expand(int level, int id)
    {
        auto const& links = Map.SubzoneTracking[level][id].Connections;
        auto& row = data.rows[level][id % Snapshot::Slots];
        remaining = 0;
        if (row.stamp == data.stamp && row.id == id) return links;
        const unsigned n = links.Count();
        if (n <= limit - data.used) {
            row = {0, id, static_cast<unsigned short>(data.used), static_cast<unsigned short>(n)};
            pending = &row;
            remaining = n;
            if (!n) row.stamp = data.stamp;
        }
        return links;
    }

    auto const& Target(int level, SubzoneConnectionStruct const& edge)
    {
        auto const& target = Map.SubzoneTracking[level][edge.SubzoneID];
        if (remaining) {
            if (static_cast<unsigned>(edge.SubzoneID) > USHRT_MAX) {
                remaining = 0;
            } else {
                data.edges[data.used++] = {static_cast<unsigned short>(edge.SubzoneID),
                    target.ParentSubzoneID, static_cast<unsigned char>(target.Passability), edge.IsCrossBlock};
                if (!--remaining) pending->stamp = data.stamp;
            }
        }
        return target;
    }
};

// A reader contains no live graph, unit, metric or callback reference.
// A missing row is distinct from a complete row with zero connections.
struct Reader {
    Snapshot const& data;
    bool missed = false;
    struct Links {
        Snapshot::Edge const* edges;
        int size;
        int Count() const { return size; }
        auto const& operator[](int i) const { return edges[i]; }
    };
    Links Expand(int level, int id)
    {
        auto const& row = data.rows[level][id % Snapshot::Slots];
        if (row.stamp == data.stamp && row.id == id) return {data.edges + row.first, row.count};
        missed = true;
        return {nullptr, -1};
    }
    struct Vertex { PassabilityType Passability; int ParentSubzoneID; };
    static Vertex Target(int, Snapshot::Edge const& edge)
    {
        return {static_cast<PassabilityType>(edge.terrain), edge.ParentSubzoneID};
    }
};

struct Ban {
    int level = -1;
    unsigned from = 0, to = 0;
    void Apply(auto& work) const
    {
        work.Reset(); // size stamps and clear the previous request's bans on the owner
        if (level >= 0) work.Ban_Subzone_Edge(from, to, level);
    }
};

struct Answer {
    int distance;
    template<class Work>
    void Save(Work const&, int result) noexcept { distance = result; }
    static int Distance(auto const& work, bool found, int radius) noexcept
    {
        // Walk_Distance for two ground endpoints.
        return found ? (std::max)(radius, 2 * (work.HierSubzonePathCount[SUBZONE_FINE] - 1)) : INT_MAX;
    }
};

inline int Radius(Cell from, Cell to)
{
    return (std::max)(abs(from.X - to.X), abs(from.Y - to.Y));
}

struct Stats {
    int retries = 0;
    bool parallel = false;
    unsigned edges = 0;
};

template<class Work>
struct Batch {
    static constexpr int Max = 64;
    static_assert(Max <= sizeof(unsigned long long) * CHAR_BIT);
    Snapshot graph;
    Work scratch[2];
    struct Query { CellSubzoneStruct end; int radius; };
    Query requests[Max];
    const std::thread::id ownerThread = std::this_thread::get_id();
    bool active = false;

    // No snapshots survive a call. The owner must not advance the simulation
    // between resolving endpoints and consuming answers. On cancellation or
    // reentry the caller must discard all output and resolve candidates anew.
    template<class Result>
    bool Run(Cpu::Pair& pair, Cell from, std::span<Cell const> goals, MZoneType zone,
        Ban ban, Result* out, Stats& stats, std::stop_token stop = {},
        unsigned limit = Snapshot::Limit)
    {
        if (std::this_thread::get_id() != ownerThread || active ||
            goals.size() < 3 || goals.size() > Max || stop.stop_requested() ||
            unsigned(zone) >= MZONE_COUNT || limit > Snapshot::Limit || ban.level >= SUBZONE_COUNT ||
            ban.level < -1 || ban.from > USHRT_MAX || ban.to > USHRT_MAX || !out) return false;
        active = true;
        struct Release { bool& flag; ~Release() { flag = false; } } release{active};
        stats = {};
        auto& owner = scratch[0];
        try {
            ban.Apply(owner);
            ban.Apply(scratch[1]);
        } catch (std::bad_alloc const&) {
            return false; // preflight failed before any result was published
        }
        graph.Begin(zone);
        const auto start = Map.CellSubzones[Map.Get_Cell_Zone_Index(from)];
        const int count = static_cast<int>(goals.size());
        // Freeze only the active prefix, seeding once per three pairs in
        // this same pass. All map lookups precede worker publication.
        constexpr int group = 7;
        Capture seed{graph, limit};
        for (int i = 0; i < count; ++i) {
            requests[i] = {Map.CellSubzones[Map.Get_Cell_Zone_Index(goals[i])], Radius(from, goals[i])};
            if (i % group != 0) continue;
            owner.Advance();
            const bool found = owner.Search_Subzones(start, requests[i].end, graph.pass, seed);
            out[i].Save(owner, Answer::Distance(owner, found, requests[i].radius));
        }
        stats.edges = graph.used;

        // The main and worker halves have disjoint scratch and output slots.
        // Match the caller even outside the game's normal truncation mode.
        unsigned caller = 0;
        if (_controlfp_s(&caller, 0, 0)) return false;
        Snapshot const* data = &graph;
        Query const* input = requests;
        auto solve = [data, input, start, out, count, caller](Work& work, int first) noexcept {
            unsigned long long retry = 0;
            unsigned old = 0, mode = 0;
            const bool saved = !_controlfp_s(&old, 0, 0);
            const bool ready = saved && !_controlfp_s(&mode, caller, _MCW_RC) &&
                (mode & _MCW_RC) == (caller & _MCW_RC);
            for (int i = first; i < count; i += 2) {
                if (i % group == 0) continue;
                if (!ready) {
                    retry |= 1ull << i;
                    continue;
                }
                work.Advance();
                Reader frozen{*data};
                const bool ok = work.Search_Subzones(start, input[i].end, data->pass, frozen);
                if (frozen.missed) retry |= 1ull << i;
                else out[i].Save(work, Answer::Distance(work, ok, input[i].radius));
            }
            if (saved) _controlfp_s(&mode, old, _MCW_RC);
            return retry;
        };
        unsigned long long odd = 0, even = 0;
        const auto result = pair.Run(
            [&]() noexcept { odd = solve(owner, 1); },
            [&]() noexcept { even = solve(scratch[1], 2); }, stop);
        if (result == Cpu::Pair::Result::Cancelled) return false;
        stats.parallel = result == Cpu::Pair::Result::Parallel;

        // Only the owner may retry. Each unresolved request needs its own
        // live search. Consume those bits in input order without rescanning
        // the successful slots or synchronizing for individual misses.
        for (auto mask = odd | even; mask; mask &= mask - 1) {
            const int i = std::countr_zero(mask);
            ++stats.retries;
            owner.Advance();
            const int distance = owner.Walk_Distance(from, goals[i], nullptr, false, false, zone, from, goals[i]);
            out[i].Save(owner, distance);
        }
        return !stop.stop_requested();
    }
};

} // namespace YR::Tests::WalkBatch
