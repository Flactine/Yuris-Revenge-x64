// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Standalone ground walk experiment. See check_cpu15.ps1. Never linked
// into the simulation. Instantiate only the shared search with test views.
// The reference path comes from the regular game's unmodified astar.obj.
#define NOMINMAX
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include "cpu_pair.h"
#include <psapi.h>
#define YR_CPU15_GRAPH
#include "../../src/astar.cpp"
#undef YR_CPU15_GRAPH
#include "astar_batch.h"

namespace YR::Tests {
struct AStarCapacity {
    using Work = AStarClass::Hierarchy;
};
}

namespace {
using namespace YR::Tests::WalkBatch;
using Work = YR::Tests::AStarCapacity::Work;
using Pair = YR::Cpu::Pair;
using Trial = Batch<Work>;
using Goals = std::span<Cell const>;
using Clock = std::chrono::steady_clock;

#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr, "CPU-15 line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

// A synthetic three-level grid in the engine's actual adjacency containers.
// No scenario is loaded. Keep the four cells at the origin in the same
// parent for an independently predictable equal-score diamond.
struct Grid {
    static constexpr int Width = 32;
    CellSubzoneStruct cells[Width * Width]{};

    Grid()
    {
        REQUIRE(!Map.CellSubzones);
        Map.PlayRect.Width = Width - 1;
        Map.PlayRect.Height = 0;
        Map.CellSubzones = cells;
        Map.CellZoneCount = Width * Width;
        for (int level = 0; level < SUBZONE_COUNT; ++level) {
            auto& nodes = Map.SubzoneTracking[level];
            const int width = Width >> level;
            const int n = width * width;
            REQUIRE(!nodes.Count() && nodes.Resize(n));
            nodes.Set_Active(n);
            Map.SubzoneTrackingEntryCount[level] = n;
            for (int i = 0; i < n; ++i) {
                const int x = i % width, y = i / width;
                auto& node = nodes[i];
                if (level < SUBZONE_COARSE) node.ParentSubzoneID = (y / 2) * (width / 2) + x / 2;
                auto link = [&](int id) {
                    SubzoneConnectionStruct edge(id);
                    edge.IsCrossBlock = (x / 2 != (id % width) / 2 || y / 2 != (id / width) / 2);
                    REQUIRE(node.Connections.Add(edge));
                };
                if (x + 1 < width) link(i + 1);
                if (y + 1 < width) link(i + width);
                if (x) link(i - 1);
                if (y) link(i - width);
            }
            for (int i = 0; i < Width * Width; ++i)
                cells[i].SubzoneID[level] = SubzoneIndex(((i / Width) >> level) * width + ((i % Width) >> level));
        }
    }

    ~Grid()
    {
        Map.CellSubzones = nullptr;
        Map.CellZoneCount = 0;
        for (int level = 0; level < SUBZONE_COUNT; ++level) {
            Map.SubzoneTracking[level].Clear();
            Map.SubzoneTrackingEntryCount[level] = 0;
        }
    }
};

struct Trace : Answer {
    int lengths[SUBZONE_COUNT];
    SubzoneIndex path[SUBZONE_COUNT][Work::HierPathCapacity];

    void Save(Work const& work, int result) noexcept
    {
        Answer::Save(work, result);
        for (int l = 0; l < SUBZONE_COUNT; ++l) {
            lengths[l] = work.HierSubzonePathCount[l];
            std::copy_n(work.HierSubzonePath[l], lengths[l], path[l]);
        }
    }
    void Compare(Trace const& other) const
    {
        REQUIRE(distance == other.distance);
        for (int l = 0; l < SUBZONE_COUNT; ++l) {
            REQUIRE(lengths[l] == other.lengths[l]);
            REQUIRE(!std::memcmp(path[l], other.path[l], lengths[l] * sizeof(SubzoneIndex)));
        }
    }
};

struct CancelAnswer : Answer {
    std::stop_source* cancel = nullptr;
    void Save(Work const& work, int result) noexcept
    {
        Answer::Save(work, result);
        if (cancel) cancel->request_stop();
    }
};

struct Fixture {
    Work live;
    Trial batch;
    Pair one{false}, two;
    Cell start{0, 0};
    Trace baseline[Trial::Max], actual[Trial::Max];
    int compared = 0;

    template<class Result>
    void Direct(Goals goals, MZoneType zone, Ban ban, Result* out)
    {
        ban.Apply(live);
        for (const auto& end : goals) {
            live.Advance();
            const int distance = live.Walk_Distance(start, end, nullptr, false, false, zone, start, end);
            out++->Save(live, distance);
        }
    }

    Stats Check(Goals goals, MZoneType zone = MZONE_NORMAL, Ban ban = {}, unsigned limit = Snapshot::Limit)
    {
        Direct(goals, zone, ban, baseline);
        Stats stats;
        for (auto* pool : {&one, &two}) {
            for (size_t i = 0; i < goals.size(); ++i) actual[i].distance = -1;
            REQUIRE(batch.Run(*pool, start, goals, zone, ban, actual, stats, {}, limit));
            REQUIRE(stats.parallel == pool->Enabled());
            for (int i = 0; i < int(goals.size()); ++i) {
                baseline[i].Compare(actual[i]);
                ++compared;
            }
        }
        return stats;
    }

    void Verify()
    {
        const Cell diagonal(1, 1);
        const Cell diamond[] = {diagonal, Cell(0, 1), diagonal, Cell(1, 0), diagonal};
        auto& fine = Map.SubzoneTracking[SUBZONE_FINE];
        REQUIRE(!Check(diamond).retries && actual[4].path[0][1] == 1 && actual[4].distance == 4);
        // Invert connection order. The heap's equal scores must follow the
        // original ordered expansion, independent of batch completion order.
        std::swap(fine[0].Connections[0], fine[0].Connections[1]);
        REQUIRE(!Check(diamond).retries && actual[4].path[0][1] == Grid::Width);
        Check(diamond, MZONE_NORMAL, {SUBZONE_FINE, Grid::Width, 0});
        REQUIRE(actual[4].path[0][1] == 1);
        fine[1].Passability = PASSABLE_BLOCKED;
        Check(diamond, MZONE_NORMAL, {SUBZONE_FINE, 0, Grid::Width});
        REQUIRE(actual[4].distance == INT_MAX);
        Check(diamond);
        REQUIRE(actual[4].path[0][1] == Grid::Width);
        fine[1].Passability = PASSABLE_LAND;
        std::swap(fine[0].Connections[0], fine[0].Connections[1]);
        Check(diamond);
        REQUIRE(actual[4].path[0][1] == 1);
        fine[1].ParentSubzoneID = 1;
        fine[1].Passability = PASSABLE_CRUSH;
        Check(diamond, MZONE_CRUSHER);
        REQUIRE(actual[4].path[0][1] == 1);
        fine[1].ParentSubzoneID = 0;
        fine[1].Passability = PASSABLE_LAND;

        // A full zero-length row proves failure. An absent row proves nothing.
        fine[0].Connections.Set_Active(0);
        REQUIRE(!Check(diamond).retries && actual[4].distance == INT_MAX);
        fine[0].Connections.Set_Active(2);
        REQUIRE(Check(diamond, MZONE_NORMAL, {}, 0).retries == 4);
        REQUIRE(Check(diamond, MZONE_NORMAL, {}, 1).retries == 4);
        batch.graph.stamp = UINT_MAX;
        REQUIRE(!Check(diamond).retries);
        // Mutate the live graph on the owner AFTER joining. A frozen reader
        // must still follow the previous route. Evicting its source row must
        // instead request a retry, even if the slot's stamp still matches.
        fine[1].Passability = PASSABLE_OUTSIDE;
        auto& local = batch.scratch[1];
        auto replay = [&] {
            local.Advance();
            Reader frozen{batch.graph};
            const bool ok = local.Search_Subzones(Map.CellSubzones[0], batch.requests[0].end,
                batch.graph.pass, frozen);
            return ok && !frozen.missed;
        };
        REQUIRE(replay() && local.HierSubzonePath[0][1] == 1);
        batch.graph.rows[SUBZONE_FINE][0].id += Snapshot::Slots;
        REQUIRE(!replay());
        Check(diamond);
        REQUIRE(actual[4].path[0][1] == Grid::Width);
        fine[1].Passability = PASSABLE_LAND;
        const Cell mixed[] = {start, Cell(14, 7), Cell(15, 16), start, Cell(31, 31)};
        REQUIRE(Check(mixed).retries == 3);
        Stats stats;
        std::stop_source cancelled;
        cancelled.request_stop();
        REQUIRE(!batch.Run(two, start, diamond, MZONE_NORMAL, {}, actual, stats, cancelled.get_token()));
        std::stop_source during;
        CancelAnswer pending[std::size(diamond)];
        pending[2].cancel = &during;
        REQUIRE(!batch.Run(two, start, diamond, MZONE_NORMAL, {}, pending, stats, during.get_token()));
        REQUIRE(during.stop_requested() && !batch.active && !Check(diamond).retries);
        batch.active = true;
        REQUIRE(!batch.Run(two, start, diamond, MZONE_NORMAL, {}, actual, stats));
        batch.active = false;
        Cell many[Trial::Max + 1];
        REQUIRE(!batch.Run(two, start, many, MZONE_NORMAL, {}, actual, stats));
        std::fill_n(many, Trial::Max, diagonal);
        // The last slot (63) is a seed. Exercise the highest possible retry
        // bits in both halves and confirm that no seed is dispatched twice.
        REQUIRE(Check(Goals(many, Trial::Max), MZONE_NORMAL, {}, 0).retries == 54);
        REQUIRE(!batch.Run(two, start, Goals(mixed, 2), MZONE_NORMAL, {}, actual, stats));
        REQUIRE(!batch.Run(two, start, diamond, MZONE_NONE, {}, actual, stats));
        if (two.Enabled()) {
            bool rejected = false;
            two.Run([]() noexcept {}, [&]() noexcept {
                rejected = !batch.Run(two, start, diamond, MZONE_NORMAL, {}, actual, stats);
            });
            REQUIRE(rejected);
        }
        unsigned word = 0;
        REQUIRE(!_controlfp_s(&word, _RC_NEAR, _MCW_RC));
        Check(mixed);
        REQUIRE(!_controlfp_s(&word, 0, 0) && (word & _MCW_RC) == _RC_NEAR);
        REQUIRE(!_controlfp_s(&word, _RC_CHOP, _MCW_RC));

        // Occupancy is a separate owner-side acceptance condition, never
        // part of graph reachability. A later blockage must veto a valid walk.
        CellClass tile;
        tile.Land = LAND_CLEAR;
        tile.Height = 0;
        tile.IsUnderBridge = true;
        tile.Flag.Composite = tile.BridgeFlag.Composite = 0;
        const auto oldCost = ::Ground[LAND_CLEAR].Cost[SPEED_TRACK];
        ::Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
        Check(diamond);
        auto accept = [&](bool bridge) {
            return actual[4].distance <= 4 && tile.Is_Clear_To_Move(SPEED_TRACK, false, false,
                -1, MZONE_NORMAL, bridge ? BRIDGE_CELL_HEIGHT : 0);
        };
        REQUIRE(accept(false) && accept(true));
        tile.Flag.Occupy.Vehicle = 1;
        REQUIRE(!accept(false) && accept(true));
        tile.BridgeFlag.Occupy.Vehicle = 1;
        tile.Flag.Occupy.Vehicle = 0;
        REQUIRE(accept(false) && !accept(true));
        ::Ground[LAND_CLEAR].Cost[SPEED_TRACK] = oldCost;

        // Deterministically vary common origins, destinations and passability.
        // Alternate repeats (covered) and unrelated endpoints (partial hits).
        unsigned state = 382;
        auto next = [&] { state = state * 1664525u + 1013904223u; return int(state >> 27); };
        auto cell = [&] { const int x = next(); return Cell(x, next()); };
        for (int trial = 0; trial < 96; ++trial) {
            start = cell();
            const int n = 3 + (trial * 17) % (Trial::Max - 2);
            const auto obstacle = cell();
            const int blocked = obstacle.Y * Grid::Width + obstacle.X;
            fine[blocked].Passability = PASSABLE_OUTSIDE;
            for (int i = 0; i < n; ++i) many[i] = (i % 3 == 2) ? many[0] : cell();
            Check(Goals(many, n), MZONE_NORMAL, {trial % SUBZONE_COUNT, 0, 1});
            fine[blocked].Passability = PASSABLE_LAND;
        }
        start = Cell(0, 0);
        // Last test on this grid: a chain at and just beyond the engine's
        // representable route length, with upper levels kept at one node.
        for (int i = 0; i <= Work::HierPathCapacity; ++i) {
            fine[i].Connections.Reset_Active();
            fine[i].ParentSubzoneID = 0;
            Map.CellSubzones[i].SubzoneID[SUBZONE_COARSE] = 0;
            Map.CellSubzones[i].SubzoneID[SUBZONE_ROUGH] = 0;
            if (i < Work::HierPathCapacity) REQUIRE(fine[i].Connections.Add(SubzoneConnectionStruct(i + 1)));
        }
        const Cell last((Work::HierPathCapacity - 1) % Grid::Width, (Work::HierPathCapacity - 1) / Grid::Width);
        const Cell over(Work::HierPathCapacity % Grid::Width, Work::HierPathCapacity / Grid::Width);
        const Cell chain[]{over, last, over, last, over};
        REQUIRE(!Check(chain).retries);
        REQUIRE(actual[2].distance == INT_MAX && !actual[2].lengths[0]);
        REQUIRE(actual[3].distance == 2 * (Work::HierPathCapacity - 1) &&
            actual[3].lengths[0] == Work::HierPathCapacity);
        std::printf("CPU15 pass worker=%d comparisons=%d batch_bytes=%zu snapshot_bytes=%zu\n",
            two.Enabled(), compared, sizeof(Trial), sizeof(Snapshot));
    }
};

unsigned long long CpuTime()
{
    FILETIME start, end, kernel, user;
    REQUIRE(GetProcessTimes(GetCurrentProcess(), &start, &end, &kernel, &user));
    return std::bit_cast<unsigned long long>(kernel) + std::bit_cast<unsigned long long>(user);
}

unsigned long long Cycles()
{
    unsigned long long value = 0;
    REQUIRE(QueryProcessCycleTime(GetCurrentProcess(), &value));
    return value;
}

// Six permutations, one whole batch per sample, no path copies or writes
// to disk inside the clock. Include endpoint resolution, the seed searches,
// dispatch, join, ordered retries and consumption of every distance.
void Compare(Fixture& f, const char* label, Goals goals, bool spaced = false)
{
    const auto expected = f.Check(goals);
    std::array<Answer, Trial::Max> out;
    auto run = [&](int mode) {
        if (!mode) f.Direct(goals, MZONE_NORMAL, {}, out.data());
        else {
            Stats stats;
            REQUIRE(f.batch.Run(mode == 1 ? f.one : f.two, f.start, goals, MZONE_NORMAL,
                {}, out.data(), stats));
            REQUIRE(stats.retries == expected.retries);
        }
        unsigned hash = 0;
        for (size_t i = 0; i < goals.size(); ++i) hash = 31u * hash + unsigned(out[i].distance);
        return hash;
    };
    const auto digest = run(0);
    for (int i = 0; i < 18; ++i) REQUIRE(run(i % 3) == digest);
    constexpr const char* modes[] = {"live", "frozen", "pair"};
    for (int trial = 0; trial < 6; ++trial) {
        for (int k = 0; k < 3; ++k) {
            const int mode = (trial + (trial < 3 ? k : 2 * k)) % 3;
            std::array<double, 101> us;
            double sum = 0;
            const auto cpu = CpuTime();
            const auto cycles = Cycles();
            for (auto& sample : us) {
                if (spaced) Sleep(1);
                const auto begin = Clock::now();
                const unsigned value = run(mode);
                sample = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
                sum += sample;
                REQUIRE(value == digest);
            }
            const auto usedCycles = Cycles() - cycles;
            const auto used = CpuTime() - cpu;
            std::sort(us.begin(), us.end());
            std::printf("%s,%zu,%s,%d,%zu,%u,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%llu,%llu,%08x\n",
                label, goals.size(), modes[mode], trial, us.size(), mode ? expected.edges : 0,
                mode ? expected.retries : 0, sum / us.size(), us[50], us[95], us[99], us[100], used,
                usedCycles / us.size(), digest);
        }
    }
}

void Bench(Fixture& f)
{
    REQUIRE(f.two.Enabled());
    std::puts("case,count,mode,trial,samples,edges,retries,mean_us,p50_us,p95_us,p99_us,max_us,cpu_100ns,cycles_per_batch,hash");
    Cell goals[32];
    // Longest corridor first, then distinct destinations along the same row.
    for (int i = 0; i < 32; ++i) goals[i] = Cell(31 - i, 0);
    Compare(f, "short", Goals(goals + 28, 4));
    Compare(f, "corridor", Goals(goals, 8));
    Compare(f, "corridor", goals);
    Compare(f, "spaced", goals, true);
    for (int i = 0; i < 32; ++i) goals[i] = Cell(31 - i % 8, 31 - i / 8);
    Compare(f, "cluster", goals);
    for (int i = 0; i < 32; ++i) goals[i] = Cell((11 * i + 3) % 32, (19 * i + 7) % 32);
    Compare(f, "mixed", goals);
    PROCESS_MEMORY_COUNTERS memory{};
    REQUIRE(GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory)));
    std::printf("peak_working_set=%zu\n", memory.PeakWorkingSetSize);
}
}

int main(int argc, char** argv)
{
    if (argc != 1 && (argc != 2 || std::strcmp(argv[1], "--bench"))) {
        std::fputs("usage: cpu15_check [--bench]\n", stderr);
        return 2;
    }
    unsigned word = 0;
    REQUIRE(!_controlfp_s(&word, _RC_CHOP, _MCW_RC));
    auto fixture = std::make_unique<Fixture>();
    {
        Grid grid;
        fixture->Verify();
    }
    if (argc == 2) {
        Grid grid;
        Bench(*fixture);
    }
    return 0;
}
