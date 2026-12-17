// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Derived from src/astar.cpp and src/house.cpp. EA Section 7 terms apply (COPYING.md).
//
// Standalone x64 experiment, never linked into the simulation. From an x64
// developer prompt in a private output directory with SRC and GEN pointing
// at the repository and a configured native build respectively:
// ml64 /c "%GEN%\fastmathtab_x64.asm"
// cl /std:c++20 /EHsc /MD /O2 /Ob1 /Gy /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /I"%GEN%\legacy-headers" "%SRC%\modern\game\cpu05c_check.cpp" "%SRC%\src\fastmath.cpp" fastmathtab_x64.obj /link /OPT:REF /INCREMENTAL:NO
// Run without arguments for differential checks, --bench for hot scores,
// and --spaced for placement scores plus ordered ranking after an idle gap.

#define NOMINMAX
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <float.h>
#include <string_view>
#include "cpu_pair.h"
#include "always.h"
#include "face.h"
#include "index.h"
#include "nodes.h"
#include "passblty.hh"
#include "priority.h"

namespace {
using YR::Cpu::Pair;
using Clock = std::chrono::steady_clock;
static_assert(sizeof(void*) == 8);

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "CPU-05C line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

// startup.cpp selects truncation. Do this once per thread before the first
// batch, including inline fallback. Never infer the worker's FP environment.
bool SetRounding() noexcept
{
    unsigned word = 0;
    return !_controlfp_s(&word, _RC_CHOP, _MCW_RC) && (word & _MCW_RC) == _RC_CHOP;
}

// Only score one extracted node's ordered connections. Region_Threat and
// all map reads stay on the caller. Visits, bans, parent tests, budget and
// Insert/Extract_Min are ordered and cannot be evaluated by the worker.
struct Expansion {
    static constexpr int Limit = 32;
    struct Input { int threat; PassabilityType pass; bool cross; };
    struct Context { float parent; double avoidance; };
    using Score = float;
    Context context{17.03125f, 0.375};
    Input edges[Limit];

    Expansion()
    {
        for (int i = 0; i < Limit; ++i)
            edges[i] = {(37 * i) % 151, PassabilityType(i % PASSABLE_COUNT), (i & 2) != 0};
        edges[0] = edges[1] = edges[5] = {0, PASSABLE_LAND, false};
    }

    // Direct scalar expression from Find_Path_Hierarchical, including the
    // initial float addition before promotion to double.
    float Original(int i) const noexcept
    {
        static constexpr float costs[PASSABLE_COUNT] = {1, 0, 0, 1, 1, 0, 1, 1};
        const Input& e = edges[i];
        int threat = 0;
        if (context.avoidance > 0.00001) threat = int(e.threat * context.avoidance);
        return float(costs[e.pass] + context.parent + double(threat) + (e.cross ? 0.001 : 0.0));
    }

    Input Capture(int i) const noexcept { return edges[i]; }
    static float Calculate(Context c, Input e, int) noexcept
    {
        constexpr float cost[] = {1, 0, 0, 1, 1, 0, 1, 1};
        static_assert(std::size(cost) == PASSABLE_COUNT);
        const float base = cost[e.pass] + c.parent;
        const int threat = c.avoidance > 0.00001 ? int(double(e.threat) * c.avoidance) : 0;
        return float(double(base) + threat + (e.cross ? 0.001 : 0.0));
    }

    static void CheckOrder(const float* original, const float* replay, int n)
    {
        AStarHierarchicalNode a[Limit], b[Limit];
        PriorityQueueClass<AStarHierarchicalNode> left(Limit + 1), right(Limit + 1);
        for (int i = 0; i < n; ++i) {
            a[i].Score = original[i];
            b[i].Score = replay[i];
            CHECK(left.Insert(a[i]) && right.Insert(b[i]));
        }
        for (int i = 0; i < n; ++i)
            CHECK(left.Extract_Min() - a == right.Extract_Min() - b);
    }
};

// Where_To_Place_Building uses the candidate index as a tie breaker. Only
// the two named scoring callbacks are represented. No lookup, RNG, placement
// validation, PrefersCenter or first-success logic is moved into a task.
struct Placement {
    static constexpr int Limit = 2048;
    static constexpr int Width = 64;
    struct Input { short dx, dy; int coverage; };
    struct Context { bool defense; int facing; };
    using Score = int;
    Context context{false, FACING_NONE};
    Cell center{32, 32};
    Cell cells[Limit];
    int area[Width * Width];

    Placement()
    {
        for (int i = 0; i < Width * Width; ++i) area[i] = (i * 13) % 19;
        for (int i = 0; i < Limit; ++i) {
            const int pos = (i * 997 + 2080) % (Width * Width);
            cells[i] = Cell(pos % Width, pos / Width);
        }
    }

    int Original(int i) const noexcept
    {
        const Cell cell = cells[i];
        const int x = cell.X - center.X, y = cell.Y - center.Y;
        if (!context.defense) return i + 1000 * MAX(abs(x), abs(y));
        const int value = area[cell.X + cell.Y * Width];
        int offset = 0;
        if (context.facing != FACING_NONE) {
            DirType dir(fastmath::atan2(double(-y), double(x)));
            offset = abs(DIR_STEP_8 * context.facing - dir.As_Dir256());
            if (offset >= DIR_STEP_2) offset = DIR_MAX - offset;
        }
        return i + 1000 * (offset + value * 128);
    }

    Input Capture(int i) const noexcept
    {
        const Cell c = cells[i];
        return {short(c.X - center.X), short(c.Y - center.Y),
                context.defense ? area[c.X + c.Y * Width] : 0};
    }
    static int Calculate(Context c, Input v, int ordinal) noexcept
    {
        if (!c.defense) return 1000 * (std::max)(abs(int(v.dx)), abs(int(v.dy))) + ordinal;
        int penalty = 0;
        if (c.facing != FACING_NONE) {
            const int dir = DirType(fastmath::atan2(-int(v.dy), int(v.dx))).As_Dir256();
            const int diff = abs(dir - c.facing * DIR_STEP_8);
            penalty = (std::min)(diff, DIR_MAX - diff);
        }
        return ordinal + (v.coverage * 128 + penalty) * 1000;
    }

    void CheckOrder(const int* original, const int* replay, int n) const
    {
        IndexClass<int, Cell> left, right;
        for (int i = 0; i < n; ++i) {
            CHECK(left.Add_Index(original[i], cells[i]));
            CHECK(right.Add_Index(replay[i], cells[i]));
        }
        for (int i = 0; i < n; ++i)
            CHECK(left.Fetch_By_Position(i) == right.Fetch_By_Position(i));
    }
};

// No request can outlive Run. The only extra passes are one capture and one
// replay of the active prefix per batch. Capturing is required to sever all
// source references. Differential checks are always outside the timer.
template<class Source>
struct Batch {
    using Input = typename Source::Input;
    using Score = typename Source::Score;
    Input snapshot[Source::Limit];
    alignas(64) Score scores[Source::Limit];

    __declspec(noinline) void Direct(const Source& source, int count)
    {
        for (int i = 0; i < count; ++i) scores[i] = source.Original(i);
    }

    __declspec(noinline) Pair::Result Replay(Pair& pair, const Source& source, int count)
    {
        if (count < 2 || count > Source::Limit) return Pair::Result::Cancelled;
        for (int i = 0; i < count; ++i) snapshot[i] = source.Capture(i);
        const int split = count / 2;
        const Input* input = snapshot;
        auto run = [input, out = scores, c = source.context](int begin, int end) noexcept {
            for (int i = begin; i < end; ++i) out[i] = Source::Calculate(c, input[i], i);
        };
        return pair.Run([=]() noexcept { run(0, split); }, [=]() noexcept { run(split, count); });
    }
};

template<class Source>
void Verify(Pair& pair, const Source& source, int count)
{
    Batch<Source> original, trial;
    if (count < 2 || count > Source::Limit) {
        CHECK(trial.Replay(pair, source, count) == Pair::Result::Cancelled);
        return;
    }
    original.Direct(source, count);
    std::memset(trial.scores, 0xff, sizeof(trial.scores));
    CHECK(trial.Replay(pair, source, count) == (pair.Enabled() ? Pair::Result::Parallel : Pair::Result::Serial));
    for (int i = 0; i < count; ++i)
        CHECK(std::bit_cast<unsigned>(original.scores[i]) == std::bit_cast<unsigned>(trial.scores[i]));
    source.CheckOrder(original.scores, trial.scores, count);
}

void CheckCases(Pair& pair)
{
    Expansion edges;
    for (double factor : {0.0, 0.00001, 0.000011, 0.375, 1.25}) {
        edges.context.avoidance = factor;
        for (int n = 0; n <= Expansion::Limit + 1; ++n) Verify(pair, edges, n);
        edges.context.parent += 4096.0f;
        edges.edges[2].threat += 35791;
    }
    Placement cells;
    cells.cells[0] = Cell(33, 32);
    cells.cells[1000] = cells.center;
    CHECK(cells.Original(0) == cells.Original(1000)); // equal keys across the split
    for (int facing = -2; facing < 8; ++facing) {
        cells.context = {facing != -2, facing < 0 ? FACING_NONE : facing};
        for (int n : {0, 1, 2, 7, 142, 209, 288, 1001, 2048, 2049}) Verify(pair, cells, n);
        ++cells.area[2080];
    }
}

// Use groups of calls so the clock's resolution doesn't dominate small
// serial batches. CPU time is for the process, not just the submitter.
unsigned long long CpuTicks()
{
    FILETIME start, end, kernel, user;
    CHECK(GetProcessTimes(GetCurrentProcess(), &start, &end, &kernel, &user));
    return std::bit_cast<unsigned long long>(kernel) + std::bit_cast<unsigned long long>(user);
}

template<class Run>
void Measure(const char* workload, int count, const char* mode, int trial, Run run)
{
    constexpr int group = 32;
    std::array<double, 101> samples;
    const auto cpu = CpuTicks();
    for (auto& sample : samples) {
        const auto begin = Clock::now();
        for (int j = 0; j < group; ++j) run();
        sample = std::chrono::duration<double, std::nano>(Clock::now() - begin).count() / group;
    }
    const auto ticks = CpuTicks() - cpu;
    std::sort(samples.begin(), samples.end());
    std::printf("%s,%d,%s,%d,%zu,%.2f,%.2f,%.2f,%llu\n", workload, count, mode, trial,
        group * samples.size(), samples[50], samples[95], samples[99], ticks);
}

template<class Source>
void Compare(const char* label, const Source& source, int count, Pair& serial, Pair& pair)
{
    Batch<Source> baseline, packed, split;
    auto direct = [&] { baseline.Direct(source, count); };
    auto one = [&] { CHECK(packed.Replay(serial, source, count) == Pair::Result::Serial); };
    auto two = [&] { CHECK(split.Replay(pair, source, count) == Pair::Result::Parallel); };
    auto compare = [&] {
        const auto bytes = count * sizeof(typename Source::Score);
        CHECK(!std::memcmp(baseline.scores, packed.scores, bytes));
        CHECK(!std::memcmp(baseline.scores, split.scores, bytes));
    };
    for (int i = 0; i < 64; ++i) {
        direct();
        one();
        two();
    }
    compare();
    // All six permutations so no mode is consistently first or last.
    for (int trial = 0; trial < 6; ++trial) {
        for (int j = 0; j < 3; ++j) {
            switch ((trial + (trial < 3 ? j : 2 * j)) % 3) {
            case 0: Measure(label, count, "direct", trial, direct); break;
            case 1: Measure(label, count, "packed", trial, one); break;
            case 2: Measure(label, count, "pair", trial, two); break;
            }
        }
        compare();
    }
}

void Benchmark(Pair& serial, Pair& pair)
{
    CHECK(pair.Enabled());
    std::puts("workload,count,mode,trial,calls,p50_group_ns_per_call,p95_group_ns_per_call,p99_group_ns_per_call,process_cpu_100ns");
    for (int i = 0; i < 6; ++i)
        Measure("handoff", 0, "pair", i, [&] {
            CHECK(pair.Run([]() noexcept {}, []() noexcept {}) == Pair::Result::Parallel);
        });
    // Synthetic batches sized from five seven-AI snapshots, plus stress
    // cases. Counts describe the saved data, not in-game request frequency.
    Expansion edges;
    for (int n : {8, 22, 32}) Compare("edge", edges, n, serial, pair);
    Placement cells;
    for (int n : {142, 226, 288, 2048}) {
        cells.context = {false, FACING_NONE};
        Compare("distance", cells, n, serial, pair);
        cells.context = {true, FACING_W};
        Compare("defense", cells, n, serial, pair);
    }
}

// A placement decision may be separated from the last one by many frames.
// Keep the original interleaved score + Add_Index as the baseline. In the
// trial, charge the additional caller pass that feeds scores to IndexClass.
// Include the same ranking allocations and sort on both sides. Each pair
// sleeps once outside the timer, with the first mode alternating per sample.
void Spaced(Pair& pair, const Placement& source, int n)
{
    Batch<Placement> batch;
    Cell sorted[2][Placement::Limit];
    for (int trial = 0; trial < 6; ++trial) {
        double ns[2][101];
        for (int sample = 0; sample < 101; ++sample) {
            Sleep(1);
            for (int j = 0; j < 2; ++j) {
                const int split = (sample + trial + j) % 2;
                const auto start = Clock::now();
                {
                    IndexClass<int, Cell> ranking;
                    if (split) CHECK(batch.Replay(pair, source, n) == Pair::Result::Parallel);
                    for (int i = 0; i < n; ++i)
                        CHECK(ranking.Add_Index(split ? batch.scores[i] : source.Original(i), source.cells[i]));
                    for (int i = 0; i < n; ++i) sorted[split][i] = ranking.Fetch_By_Position(i);
                }
                ns[split][sample] = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
            }
            for (int i = 0; i < n; ++i) CHECK(sorted[0][i] == sorted[1][i]);
        }
        for (int mode = 0; mode < 2; ++mode) {
            auto& row = ns[mode];
            std::sort(std::begin(row), std::end(row));
            std::printf("%s,%d,%s,%d,101,%.0f,%.0f,%.0f\n", source.context.defense ? "defense" : "distance",
                        n, mode ? "pair" : "direct", trial, row[50], row[95], row[99]);
        }
    }
}
} // namespace

int main(int argc, char** argv)
{
    CHECK(SetRounding());
    Pair serial(false), pair;
    bool ready = false;
    pair.Run([]() noexcept {}, [&]() noexcept { ready = SetRounding(); });
    CHECK(ready);
    if (argc == 2 && std::string_view(argv[1]) == "--bench") {
        Benchmark(serial, pair);
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--spaced") {
        CHECK(pair.Enabled());
        std::puts("workload,count,mode,trial,calls,p50_ns,p95_ns,p99_ns");
        Placement cells;
        Spaced(pair, cells, 288);
        cells.context = {true, FACING_W};
        Spaced(pair, cells, 288);
        Spaced(pair, cells, 2048);
        return 0;
    }
    CHECK(argc == 1);
    CheckCases(serial);
    CheckCases(pair);
    std::printf("CPU-05C score bits and order passed, worker=%d, edge/cell scratch bytes=%zu/%zu\n",
                pair.Enabled(), sizeof(Batch<Expansion>), sizeof(Batch<Placement>));
    return 0;
}
