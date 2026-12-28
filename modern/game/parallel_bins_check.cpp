// SPDX-License-Identifier: GPL-3.0-or-later
#include "parallel_bins.h"
#include "world_geometry.h"
#include "../display/dx11_scene_effects.h"
#include "../display/raster_preparation.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <random>
#include <string_view>

namespace YR::Display::RasterBins {
// Block the actual work item at a deterministic point, without a sleep or
// timeout in the rendering path. Its context must outlive the slot.
struct PreparationTest {
    HANDLE gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    PreparationSlot slot;

    static void CALLBACK Held(PTP_CALLBACK_INSTANCE instance, void* context, PTP_WORK work)
    {
        auto& test = *static_cast<PreparationTest*>(context);
        WaitForSingleObject(test.gate, 5000);
        PreparationSlot::Compute(instance, &test.slot, work);
    }

    bool Hold()
    {
        slot.Drain();
        ResetEvent(gate);
        return gate && (slot.work = Workers::SharedPool().Create(Held, this, 1)) != nullptr;
    }

    void Finish()
    {
        SetEvent(gate);
        WaitForThreadpoolWorkCallbacks(slot.work, FALSE);
    }

    ~PreparationTest()
    {
        if (gate) SetEvent(gate);
        slot.Drain();
        if (gate) CloseHandle(gate);
    }
};
}

namespace {
using namespace YR::Display;
using namespace YR::Display::RasterBins;
using YR::Cpu::Pair;
using Commands = std::vector<SpriteRasterCommand>;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #x); return false; } } while(false)

bool Equal(const Output& a, const Output& b)
{
    const RECT& x = a.work.bounds;
    const RECT& y = b.work.bounds;
    return a.work.direct == b.work.direct && a.work.longRuns == b.work.longRuns &&
        x.left == y.left && x.top == y.top && x.right == y.right && x.bottom == y.bottom &&
        a.indices == b.indices && std::equal(a.bins.begin(), a.bins.end(), b.bins.begin(), b.bins.end(),
            [](CommandBin l, CommandBin r) { return l.first == r.first && l.count == r.count; });
}

// Independent oracle for small grids. Intersect half-open rectangles directly,
// so a common bug in Visit cannot make the serial and parallel checks agree.
bool Oracle(Grid grid, const Commands& cmds, const Output& out)
{
    CHECK(out.bins.size() == grid.size);
    std::size_t pos = 0;
    for (unsigned k = 0; k < grid.size; ++k) {
        const int x = int(k % grid.across) * 16, y = int(k / grid.across) * 8;
        const auto bin = out.bins[k];
        CHECK(bin.first == pos);
        for (unsigned i = 0; i < cmds.size(); ++i) {
            const auto& c = cmds[i];
            if (c.x < x + 16 && c.x + c.width > x && c.y < y + 8 && c.y + c.height > y) {
                CHECK(pos < out.indices.size() && out.indices[pos++] == i);
            }
        }
        CHECK(pos == std::size_t(bin.first) + bin.count);
    }
    return pos == out.indices.size();
}

bool Baseline(Grid grid, const Commands& commands, Output& out, bool initialize)
{
    out.work = {};
    return Serial(grid, commands, out.bins, out.indices, [&](unsigned, const auto& c) {
        out.work.Include(c, initialize);
        return true;
    });
}

Commands Generate(unsigned width, unsigned height, unsigned count, unsigned extent, unsigned seed)
{
    std::mt19937 rng(seed);
    Commands cmds(count);
    for (auto& c : cmds) {
        c.x = rng() % width;
        c.y = rng() % height;
        c.width = (std::min)(width - c.x, 1u + unsigned(rng() % extent));
        c.height = (std::min)(height - c.y, 1u + unsigned(rng() % (extent / 2 + 1)));
        switch (rng() % 5) {
        case 0: c.mode = SceneRasterMode::Terrain; break;
        case 1: c.mode = SceneRasterMode::Blend25; break;
        case 2: c.mode = SceneRasterMode::IndexedSprite; break;
        case 3: c.Bind_Voxel(0, 0, 0); break;
        }
    }
    return cmds;
}

bool CheckPreparation()
{
    using Result = Preparation::Result;
    if (!YR::Workers::AllowedHelpers()) {
        PreparationSlot slot;
        Preparation job;
        CHECK(Mode() == PreparationMode::Disabled);
        CHECK(!job.Start(slot, 32, 32, Commands(1, {0, 0, 1, 1})));
        return true;
    }
    PreparationSchedule schedule;
    for (const bool ready : {false, false, true, false, false, false}) {
        CHECK(schedule.TryNext());
        schedule.Finish(ready);
    }
    for (int i = 0; i < 8; ++i) CHECK(!schedule.Available() && !schedule.TryNext());
    CHECK(schedule.Available() && schedule.TryNext());
    PreparationTest test;
    const Grid grid(1919, 1081);
    std::vector<CommandBin> bins, reference;
    std::vector<std::uint16_t> indices, expected;
    const auto same = [](CommandBin a, CommandBin b) { return a.first == b.first && a.count == b.count; };
    // Completion before the consumer, late return, discard on an early
    // render failure, and reuse with a new scene.
    for (unsigned trial = 0; trial != 4; ++trial) {
        const bool blocked = trial == 1 || trial == 2;
        if (blocked) CHECK(test.Hold());
        auto source = Generate(1919, 1081, 4096 + trial, 77, 324 + trial);
        source[0].mode = SceneRasterMode::Chrono;
        source[1].mode = SceneRasterMode::DepthAntialiasLine;
        std::vector<Footprint> proof(source.size()), recorded(source.size());
        CHECK(Serial(grid, source, reference, expected, [](unsigned, const auto&) { return true; }, proof.data()));
        {
            Preparation job, other;
            CHECK(job.Start(test.slot, 1919, 1081, source));
            CHECK(!other.Start(test.slot, 1919, 1081, source));
            CHECK(!job.Start(test.slot, 1919, 1081, source));
            Commands().swap(source);
            job.PrepareOutputs(bins, indices, recorded.data());
            CHECK(recorded == proof && job.Active());
            if (!blocked) test.Finish();
            if (trial != 2) {
                CHECK(job.Resolve(bins, indices) == (blocked ? Result::Late : Result::Ready));
                CHECK(std::equal(bins.begin(), bins.end(), reference.begin(), reference.end(), same));
                CHECK(indices == expected && !job.Active());
                CHECK(job.Resolve(bins, indices) == Result::Serial);
            }
        }
        if (blocked) {
            Preparation other;
            CHECK(!other.Start(test.slot, 1919, 1081, Commands(1, {0, 0, 1, 1})));
            if (trial == 2) SetEvent(test.gate); // Drain owns the shutdown join.
            else test.Finish();
            test.slot.Drain();
        }
    }
    Preparation bounds;
    Commands huge(65537, {0, 0, 1, 1});
    CHECK(!bounds.Start(test.slot, 1919, 1081, {}) && !bounds.Start(test.slot, 1919, 1081, huge));
    huge.pop_back();
    CHECK(!bounds.Start(test.slot, 4096, 2160, huge));
    huge.back().x = (std::numeric_limits<int>::max)();
    CHECK(!bounds.Start(test.slot, 3840, 2160, huge));
    huge.back().x = 0;
    CHECK(bounds.Start(test.slot, 3840, 2160, huge));
    bounds.PrepareOutputs(bins, indices, nullptr);
    test.Finish();
    CHECK(bounds.Resolve(bins, indices) == Result::Ready && indices.size() == 65536 && indices.back() == 65535);
    CHECK(!bounds.Start(test.slot, 3840, 2160, Commands(17, {0, 0, 3840, 2160})));
    CHECK(!bounds.Active());
    // Cancel during counting, after the prefix and partway through scatter.
    // No partial result may be advertised as a completed build.
    const std::vector<Footprint> layout(513, {0, 0, 1, 1});
    for (unsigned stop : {2u, 4u, 6u}) {
        unsigned polls = 0;
        CHECK(!BuildLayout(Grid{16, 8}, std::span<const Footprint>(layout), bins, indices,
            [](unsigned, Footprint) { return true; }, nullptr, [&] { return ++polls == stop; }));
        CHECK(polls == stop);
    }
    return true;
}

bool CheckWorldGeometry()
{
    using namespace YR::Display::SpriteDetail;
    if (!YR::Workers::AllowedHelpers()) return true; // CheckPreparation covers the no-helper route.
    constexpr unsigned width = 719, height = 401, count = 4096;
    const Grid grid(width, height);
    PreparationTest test;
    WorldPublication source, replacement;
    WorldGeometry stage(test.slot);
    Preparation sealed, raster;
    // Hold the worker while the native producer edits and then releases the
    // original command allocation. Only the captured eight-byte footprints
    // may reach the worker. No publication is detached during preparation.
    CHECK(test.Hold());
    auto commands = Generate(width, height, count, 38, 17);
    std::vector<CommandBin> bins, reference;
    std::vector<std::uint16_t> indices, expected;
    CHECK(Serial(grid, commands, reference, expected, [](unsigned, const auto&) { return true; }));
    CHECK(!stage.Begin(source, 0, 24, width, height, commands));
    CHECK(stage.Begin(source, 7, 24, width, height, commands));
    const auto old = stage.Ticket();
    CHECK(old && stage.Current() && !source.Detached());
    CHECK(!stage.Begin(replacement, 8, 25, width, height, commands) && stage.Ticket() == old);
    commands.front().x = -1;
    Commands().swap(commands);
    const auto ticket = source.Take(25);
    CHECK(ticket && stage.Transfer(sealed, source, 7, 24, width, height, count));
    CHECK(!stage.Ticket() && sealed.Active() && !sealed.Take(sealed));
    CHECK(!sealed.Matches(width - 1, height, count) && !sealed.Matches(width, height + 1, count));
    CHECK(raster.Take(sealed) && !sealed.Active() && raster.Layout() && !sealed.Layout());
    CHECK(!raster.Take(sealed) && raster.Matches(width, height, count));
    CHECK(source.Return(ticket, true));
    source.Replace();
    commands = Generate(width, height, count, 29, 77);
    CHECK(!stage.Begin(source, 7, 25, width, height, commands));
    test.Finish();
    raster.PrepareOutputs(bins, indices, nullptr);
    CHECK(raster.Resolve(bins, indices) == Preparation::Result::Ready);
    CHECK(indices == expected && std::equal(bins.begin(), bins.end(), reference.begin(), reference.end(),
        [](CommandBin a, CommandBin b) { return a.first == b.first && a.count == b.count; }));
    test.slot.Drain();

    // Reject independently changed owner, version, image size, command
    // count, device, predecessor and world. No failed transfer owns a pin.
    for (unsigned mode = 0; mode != 8; ++mode) {
        source.Replace();
        CHECK(stage.Begin(source, 7, 25, width, height, commands));
        stage.Cancel(old);
        CHECK(stage.Current() && stage.Ticket() != old);
        if (mode == 1) source.Replace();
        if (mode == 7) YR::ECS::RetireWorldViews();
        CHECK(!stage.Transfer(sealed, mode == 0 ? replacement : source, 7 + (mode == 2),
            25 + (mode == 3), width - (mode == 4), height + (mode == 5), count - (mode == 6)));
        CHECK(!stage.Ticket() && !sealed.Active());
        test.slot.Drain();
    }
    source.Replace();
    CHECK(test.Hold());
    CHECK(stage.Begin(source, 7, 25, width, height, commands));
    stage.Cancel(stage.Ticket());
    CHECK(!stage.Current() && !stage.Begin(source, 7, 25, width, height, commands));
    test.Finish();
    test.slot.Drain();
    CHECK(test.Hold());
    CHECK(stage.Begin(source, 7, 25, width, height, commands));
    CHECK(stage.Transfer(sealed, source, 7, 25, width, height, count));
    sealed.PrepareOutputs(bins, indices, nullptr);
    CHECK(sealed.Resolve(bins, indices) == Preparation::Result::Late);
    CHECK(Serial(grid, commands, reference, expected, [](unsigned, const auto&) { return true; }));
    CHECK(indices == expected && std::equal(bins.begin(), bins.end(), reference.begin(), reference.end(),
        [](CommandBin a, CommandBin b) { return a.first == b.first && a.count == b.count; }));
    test.Finish();
    return true;
}

bool CursorSeparation()
{
    Cursors scratch;
    // Test growth, a non-multiple of the line size and reuse after shrinking.
    for (const auto cells : {1u, 16u, 17u, 11300u, 16u, 64800u, 1u}) {
        CHECK(scratch.Prepare(cells));
        auto* last = scratch.data.get() + cells - 1;
        auto* back = scratch.Back();
        CHECK(reinterpret_cast<std::uintptr_t>(back) - reinterpret_cast<std::uintptr_t>(last)
              >= std::hardware_destructive_interference_size);
        *last = 1;
        back[cells - 1] = 2;
        CHECK(*last == 1 && back[cells - 1] == 2);
    }
    return true;
}

bool MoveCheck()
{
    Cursors source;
    CHECK(source.Prepare(100));
    source.schedule.commands = 8192;
    auto* original = source.data.get();
    auto target = std::move(source);
    CHECK(target.capacity == 100 && target.data.get() == original && target.schedule.commands == 8192);
    CHECK(!source.capacity && !source.data && !source.Back() && !source.schedule.commands);
    CHECK(source.Prepare(50) && source.data && source.data.get() != original);
    source = std::move(target);
    CHECK(source.capacity == 100 && source.data.get() == original && source.schedule.commands == 8192);
    CHECK(!target.capacity && !target.data && !target.Back() && !target.schedule.commands);
    CHECK(target.Prepare(100) && target.data && target.data.get() != original);
    CHECK(!target.Prepare(Cursors::Limit + 1) && target.Prepare(1));
    return true;
}

struct ManualClock {
    static inline Schedule::Clock::time_point time{};
    static auto now() noexcept { return time; }
};

// Drive the real dispatch path, independent of CI preemption or timer resolution.
bool Scheduling(Pair& pair)
{
    using namespace std::chrono_literals;
    Grid grid(64, 64);
    Cursors scratch;
    Output ref, out;
    Commands dense(8192, SpriteRasterCommand{0,0,64,32});
    Commands sparse(8192, SpriteRasterCommand{0,0,1,1});
    const auto active = pair.Enabled() ? Outcome::Parallel : Outcome::Serial;
    auto run = [&](const Commands& commands, Outcome expected, bool init = false) {
        CHECK(Baseline(grid, commands, ref, init));
        CHECK(Build<ManualClock>(pair, grid, commands, init, false, out, scratch) == expected);
        CHECK(Equal(ref, out));
        return true;
    };
    ManualClock::time = Schedule::Clock::time_point{} + 1s;
    CHECK(run(dense, Outcome::Serial));
    ManualClock::time += Schedule::MaxGap - 1us;
    CHECK(run(dense, active));
    ManualClock::time += Schedule::MaxGap;
    CHECK(run(dense, Outcome::Serial));
    ManualClock::time -= 1us;
    CHECK(run(dense, Outcome::Serial));
    CHECK(run(dense, Outcome::Serial, true));
    CHECK(run(dense, active, true));
    for (int i = 0; i < 8; ++i) {
        CHECK(run(sparse, Outcome::Serial, true));
        CHECK(run(dense, active, true));
    }

    // An equal number of cells with different row strides must start cold.
    grid = Grid(128, 32);
    CHECK(run(dense, Outcome::Serial, true));
    CHECK(run(dense, active, true));

    // Exactly the index threshold, including a one-pixel boundary crossing.
    Commands edge(4096, SpriteRasterCommand{15,7,2,18});
    CHECK(run(edge, Outcome::Serial, true));
    CHECK(ref.indices.size() == Schedule::MinIndices);
    CHECK(run(edge, active, true));
    edge.pop_back();
    CHECK(run(edge, Outcome::Serial, true));
    CHECK(!scratch.schedule.commands);
    CHECK(run(dense, Outcome::Serial));

    std::stop_source stop;
    stop.request_stop();
    CHECK(Build<ManualClock>(pair, grid, dense, false, false, out, scratch, stop.get_token()) == Outcome::Cancelled);
    CHECK(run(dense, Outcome::Serial));
    CHECK(Build<ManualClock>(pair, grid, dense, false, true, out, scratch) == Outcome::Unsupported);
    CHECK(run(dense, Outcome::Serial));
    CHECK(run(dense, active));
    return true;
}

bool EstimateCheck()
{
    // Outlier-heavy regions at each extreme must leave a nonempty other
    // half. Test the largest supported grid without allocating its indices.
    Commands cmds(8192, SpriteRasterCommand{0,0,1,1});
    const SpriteRasterCommand full{0,0,3840,2160};
    CHECK(Schedule::Cut(cmds) == 0);
    std::fill_n(cmds.begin(), 1024, full);
    CHECK(Schedule::Cut(cmds) == 1024);
    std::reverse(cmds.begin(), cmds.end());
    CHECK(Schedule::Cut(cmds) == 7168);
    std::fill(cmds.begin(), cmds.end(), full);
    CHECK(Schedule::Cut(cmds) == 4096);
    // Alternating light and heavy commands stress regular probe spacing.
    for (unsigned i = 0; i < cmds.size(); i += 2) cmds[i] = {0,0,1,1};
    const auto cut = Schedule::Cut(cmds);
    CHECK(cut >= 3686 && cut <= 4506);
    return true;
}

void SkewedBatches(Commands& a, Commands& b)
{
    a.assign(8192, SpriteRasterCommand{0,0,64,32});
    b = a;
    std::fill_n(a.begin() + 4096, 4096, SpriteRasterCommand{0,0,16,32});
    std::fill_n(b.begin(), 4096, SpriteRasterCommand{0,0,16,32});
}

bool BalanceCheck(Pair& pair)
{
    Grid grid(64, 32);
    Cursors scratch;
    Output ref, out;
    Commands a, b;
    SkewedBatches(a, b);
    // Reverse the skew on every batch, retaining the very same stream.
    CHECK(Build<ManualClock>(pair, grid, a, false, false, out, scratch) == Outcome::Serial);
    for (int i = 0; i < 16; ++i) {
        const auto& cmds = i % 2 ? a : b;
        CHECK(Baseline(grid, cmds, ref, false));
        const auto cut = Schedule::Cut(cmds);
        CHECK(cut > 0 && cut < cmds.size());
        const auto status = Build<ManualClock>(pair, grid, cmds, false, false, out, scratch);
        CHECK(status == (pair.Enabled() ? Outcome::Parallel : Outcome::Serial));
        CHECK(Equal(ref, out));
        // Every command hits cell zero. Its final front cursor is the actual split.
        if (pair.Enabled()) CHECK(scratch.data[0] == cut);
        CHECK(i % 2 ? cut < 4096 : cut > 4096);
        const unsigned left = i % 2 ? cut * 16 : 4096 * 4 + (cut - 4096) * 16;
        CHECK(left * 100 >= ref.indices.size() * 44 && left * 100 <= ref.indices.size() * 56);
    }
    return true;
}

bool Verify(Pair& pair)
{
    Output ref, out;
    std::vector<std::uint16_t> compact;
    std::vector<CommandBin> bins;
    Cursors scratch;
    const auto test = [&](unsigned w, unsigned h, const Commands& c, bool init) {
        Grid grid(w, h);
        CHECK(Baseline(grid, c, ref, init));
        CHECK(Serial(grid, c, bins, compact, [](unsigned, const auto&) { return true; }));
        CHECK(std::equal(compact.begin(), compact.end(), ref.indices.begin(), ref.indices.end()));
        CHECK(std::equal(bins.begin(), bins.end(), ref.bins.begin(), ref.bins.end(),
            [](CommandBin a, CommandBin b) { return a.first == b.first && a.count == b.count; }));
        const auto cut = static_cast<unsigned>(c.size() / 2);
        const auto mode = Partition(pair, grid, c, init, out, scratch, cut);
        const bool parallel = pair.Enabled() && c.size() > 1 && grid.size <= Cursors::Limit;
        CHECK(mode == (parallel ? Outcome::Parallel : Outcome::Serial));
        CHECK(Equal(ref, out));
        if (grid.size < 500) CHECK(Oracle(grid, c, out));
        if (parallel) {
            const unsigned last = static_cast<unsigned>(c.size()) - 1;
            for (unsigned pivot : {1u, last}) {
                CHECK(Partition(pair, grid, c, init, out, scratch, pivot) == Outcome::Parallel);
                CHECK(Equal(ref, out));
            }
        }
        return true;
    };
    CHECK(test(16, 8, {}, false));
    // Opposing row deltas can meet at the same bin, including at a row
    // boundary. The last span touches the last (partial) bin of the grid.
    CHECK(test(49, 17, {{16,0,33,8}, {0,8,16,8}, {16,8,33,8}, {48,16,1,1}, {0,0,49,17}}, false));
    CHECK(test(33, 17, {{0,0,16,8}, {15,7,2,2}, {16,8,16,8}, {32,16,1,1}, {0,0,33,17}}, false));
    CHECK(test(32, 16, Commands(1001, SpriteRasterCommand{0,0,32,16}), true));
    for (unsigned i = 1; i < 401; ++i) {
        unsigned w = 1 + (i * 73) % 233, h = 1 + (i * 17) % 121;
        CHECK(test(w, h, Generate(w, h, i % 130, 240, i), i % 2 != 0));
    }
    CHECK(test(3840, 2160, Generate(3840, 2160, 16383, 128, 17), false));
    CHECK(test(3841, 2160, Generate(3841, 2160, 71, 200, 13), false));
    CHECK(scratch.capacity <= Cursors::Limit);

    Commands special(5, SpriteRasterCommand{0,0,1,1});
    special[1].mode = SceneRasterMode::DepthAntialiasLine;
    special[2].mode = SceneRasterMode::Chrono;
    special[3].Bind_Ordered_RLE(4, 0);
    Grid grid(1, 1);
    scratch.schedule.commands = 8192;
    CHECK(Build(pair, grid, special, false, true, out, scratch) == Outcome::Unsupported);
    CHECK(!scratch.schedule.commands);
    unsigned seen = 0;
    CHECK(Serial(grid, special, ref.bins, ref.indices, [&](unsigned i, const auto&) { return seen++ == i; }));
    CHECK(seen == 5 && ref.indices.size() == 2 && ref.indices[0] == 0 && ref.indices[1] == 4);
    CHECK(!Serial(grid, special, ref.bins, ref.indices, [](unsigned i, const auto&) { return i != 1; }));
    const auto accept = [](unsigned, const auto&) { return true; };
    CHECK(Serial(grid, special, bins, compact, accept));
    CHECK(compact.size() == 2 && compact[0] == 0 && compact[1] == 4);
    Commands dense(65537, SpriteRasterCommand{0,0,1,1});
    CHECK(Serial(grid, std::span(dense).first(65536), bins, compact, accept));
    CHECK(bins.front().count == 65536 && compact.back() == 65535);
    CHECK(!Serial(grid, dense, bins, compact, accept));
    CHECK(Serial(grid, dense, ref.bins, ref.indices, accept) && ref.indices.back() == 65536);
    std::stop_source cancelled;
    cancelled.request_stop();
    scratch.schedule.commands = 8192;
    CHECK(Build(pair, grid, {}, false, false, out, scratch, cancelled.get_token()) == Outcome::Cancelled);
    CHECK(!scratch.schedule.commands);
    CHECK(test(2, 2, {{0,0,1,1}, {1,1,1,1}}, false));

    CommandBin bin{};
    unsigned front = unsigned(MaxIndices - 1), back = 1;
    std::size_t total = 0;
    CHECK(Prefix({&bin, 1}, &front, &back, total) && total == MaxIndices);
    CHECK(front == 0 && back == MaxIndices);
    front = unsigned(MaxIndices);
    back = 1;
    CHECK(!Prefix({&bin, 1}, &front, &back, total));
    return true;
}

using Clock = std::chrono::steady_clock;

// Instrument only --profile. Use the same synchronous calls and keep the
// two sets of timestamps on separate cache lines. All output follows joins.
struct TaskTime {
    Clock::time_point start, end;

    template<class F>
    void Measure(F& fn) noexcept
    {
        start = Clock::now();
        fn();
        end = Clock::now();
    }
};

struct PhaseTime {
    Clock::time_point enter, leave;
    TaskTime owner;
    std::byte gap[std::hardware_destructive_interference_size];
    TaskTime worker;
};

struct BatchTime {
    PhaseTime phases[2];
    Clock::time_point begin, end;
    unsigned calls{};
};

struct TimedPair {
    Pair& pair;
    BatchTime& batch;
    bool Enabled() const noexcept { return pair.Enabled(); }

    template<class A, class B>
    Pair::Result Run(A&& owner, B&& worker, std::stop_token cancel) noexcept
    {
        if (batch.calls >= std::size(batch.phases)) return Pair::Result::Cancelled;
        auto& phase = batch.phases[batch.calls++];
        phase.enter = Clock::now();
        const auto result = pair.Run([&]() noexcept { phase.owner.Measure(owner); },
                                     [&]() noexcept { phase.worker.Measure(worker); }, cancel);
        phase.leave = Clock::now();
        return result;
    }
};

double Micros(Clock::time_point end, Clock::time_point begin)
{
    return std::chrono::duration<double, std::micro>(end - begin).count();
}

void PrintPhase(const PhaseTime& p)
{
    // Owner waits for Run to return. Worker slack is time to the same
    // boundary, not a measurement of how long the OS parked the thread.
    std::printf(",%.3f,%.3f,%.3f,%.3f,%.3f",
        Micros(p.owner.end, p.owner.start), Micros(p.worker.end, p.worker.start),
        Micros(p.leave, p.owner.end), Micros(p.leave, p.worker.end), Micros(p.worker.start, p.enter));
}

bool Profile(Pair& pair)
{
    CHECK(pair.Enabled());
    std::puts("scene,batch,cut,wall_us,owner_count_us,worker_count_us,owner_count_wait_us,"
              "worker_count_slack_us,count_start_lag_us,prefix_resize_us,worker_idle_to_fill_us,"
              "owner_fill_us,worker_fill_us,owner_fill_wait_us,worker_fill_slack_us,fill_start_lag_us");
    auto run = [&](Grid grid, const Commands& a, const Commands& b, const char* first, const char* second) {
        Output ref, out;
        Cursors scratch;
        const unsigned cuts[] = {Schedule::Cut(a), Schedule::Cut(b)};
        std::vector<BatchTime> samples(600);
        for (unsigned i = 0; i < 12; ++i) {
            const auto& cmds = i % 2 ? b : a;
            CHECK(Baseline(grid, cmds, ref, false));
            CHECK(Partition(pair, grid, cmds, false, out, scratch, cuts[i % 2]) == Outcome::Parallel);
            CHECK(Equal(ref, out));
        }
        for (unsigned i = 0; i < samples.size(); ++i) {
            auto& sample = samples[i];
            TimedPair timer{pair, sample};
            const auto& cmds = i % 2 ? b : a;
            sample.begin = Clock::now();
            const auto mode = Build(timer, grid, cmds, false, false, out, scratch);
            sample.end = Clock::now();
            CHECK((mode == Outcome::Parallel && sample.calls == 2) ||
                  (mode == Outcome::Serial && !sample.calls));
        }
        CHECK(Equal(ref, out));
        for (unsigned i = 0; i < samples.size(); ++i) {
            const auto& sample = samples[i];
            std::printf("%s,%u,%u,%.3f", i % 2 ? second : first, i, sample.calls ? cuts[i % 2] : 0,
                        Micros(sample.end, sample.begin));
            if (!sample.calls) {
                std::puts(",,,,,,,,,,,,");
                continue;
            }
            const auto& count = sample.phases[0];
            const auto& fill = sample.phases[1];
            PrintPhase(count);
            std::printf(",%.3f,%.3f", Micros(fill.enter, count.leave), Micros(fill.worker.start, count.worker.end));
            PrintPhase(fill);
            std::putchar('\n');
        }
        return true;
    };
    Commands a, b;
    SkewedBatches(a, b);
    CHECK(run(Grid(64, 32), a, b, "heavy_front", "heavy_back"));
    const auto random = Generate(1920, 1080, 8192, 96, 382);
    return run(Grid(1920, 1080), random, random, "random", "random");
}

// Manual microbenchmark only. Compare warmed buffers, alternating which
// implementation goes first. All validation and printing are outside timing.
std::uint64_t CpuTime()
{
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return 0;
    auto stamp = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return stamp(kernel) + stamp(user);
}

template<class F>
bool Measure(const char* mode, unsigned trial, unsigned n, std::size_t refs, unsigned samples, F run, const unsigned& dispatched)
{
    std::vector<double> us(samples);
    const auto start = CpuTime();
    for (auto& v : us) {
        const auto begin = Clock::now();
        CHECK(run());
        v = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
    }
    const double cpu = double(CpuTime() - start) / (10 * samples);
    std::sort(us.begin(), us.end());
    std::printf("%s,%u,%u,%zu,%u,%.3f,%.3f,%.3f,%.3f,%u\n", mode, trial, n, refs, samples,
                us[(samples-1)/2], us[(95*samples-1)/100], us[(99*samples-1)/100], cpu, dispatched);
    return true;
}

// Alternate two independently generated layouts. Include counting, resizing,
// ordered fill and work classification, but no driver calls or input generation.
bool BenchmarkWidths()
{
    std::puts("mode,trial,commands,indices,samples,p50_us,p95_us,p99_us,process_cpu_us_per_run,parallel_batches");
    const Grid grid(1920, 1080);
    for (const auto n : {2048u, 8192u, 32768u}) {
        const Commands frames[] = {Generate(1920, 1080, n, 96, 382), Generate(1920, 1080, n, 96, 383)};
        std::vector<std::uint16_t> compact;
        std::vector<unsigned> wide;
        std::vector<CommandBin> bins;
        RasterWork work;
        unsigned frame = 0;
        auto run = [&](auto& indices) {
            work = {};
            return Serial(grid, frames[frame++ % 2], bins, indices, [&](unsigned, const auto& c) {
                work.Include(c, false);
                return true;
            });
        };
        auto narrowRun = [&] { return run(compact); };
        auto wideRun = [&] { return run(wide); };
        CHECK(narrowRun());
        const auto firstRefs = compact.size();
        CHECK(narrowRun());
        const auto refs = (firstRefs + compact.size()) / 2;
        for (int i = 0; i < 6; ++i) CHECK(narrowRun() && narrowRun() && wideRun() && wideRun());
        for (unsigned trial = 0; trial < 8; ++trial) {
            for (unsigned step = 0; step < 2; ++step) {
                CHECK((trial + step) % 2
                    ? Measure("serial32", trial, n, refs, 200, wideRun, 0)
                    : Measure("serial16", trial, n, refs, 200, narrowRun, 0));
            }
            CHECK(work.direct && std::equal(compact.begin(), compact.end(), wide.begin(), wide.end()));
        }
    }
    return true;
}

bool Benchmark(Pair& pair)
{
    CHECK(pair.Enabled());
    std::puts("mode,trial,commands,indices,samples,p50_us,p95_us,p99_us,process_cpu_us_per_run,parallel_batches");
    auto empty = [&]() {
        return pair.Run([]() noexcept {}, []() noexcept {}) == Pair::Result::Parallel;
    };
    CHECK(Measure("handoff", 0, 0, 0, 4096, empty, 4096));
    for (const auto n : {128u, 2048u, 8192u, 32768u}) {
        Grid grid(1920, 1080);
        const auto cmds = Generate(1920, 1080, n, 96, 382);
        Output a, b;
        Cursors cursors;
        auto serial = [&] { return Baseline(grid, cmds, a, false); };
        unsigned dispatched = 0;
        auto adaptive = [&] {
            const auto status = Build(pair, grid, cmds, false, false, b, cursors);
            dispatched += status == Outcome::Parallel;
            return status == Outcome::Parallel || status == Outcome::Serial;
        };
        for (int i = 0; i < 12; ++i) CHECK(serial() && adaptive());
        CHECK(Equal(a, b));
        for (unsigned i = 0; i < 6; ++i) {
            for (unsigned j = 0; j != 2; ++j) {
                if ((i+j)%2 == 0) {
                    CHECK(Measure("serial", i, n, a.indices.size(), 101, serial, 0));
                } else {
                    dispatched = 0;
                    CHECK(Measure("adaptive", i, n, b.indices.size(), 101, adaptive, dispatched));
                    if (n < Schedule::MinCommands) CHECK(!dispatched);
                }
            }
            CHECK(Equal(a, b));
        }
    }
    return true;
}

// Optional offline comparison for the CPU-03 tiles-replay.dat capture.
// The file has commands but no pixel streams. Four copies at identical positions
// stress long per-bin lists without changing the grid or the order within a copy.
bool Replay(Pair& pair, const char* path)
{
    CHECK(pair.Enabled());
    std::ifstream file(path, std::ios::binary);
    constexpr unsigned capturedCommandBytes = offsetof(SpriteRasterCommand, emission);
    static_assert(capturedCommandBytes == 56);
    constexpr unsigned width = 1600, height = 900;
    Grid grid(width, height);
    std::vector<Commands> scenes(60);
    for (unsigned k = 0; k < scenes.size(); ++k) {
        unsigned header[6];
        CHECK(file.read(reinterpret_cast<char*>(header), sizeof(header)));
        const auto [index, w, h, n, slots, voxels] = header;
        CHECK(index == k * 300 + 1 && w == width && h == height && n > 1 && n <= 10000 && slots == voxels);
        auto& batch = scenes[k];
        batch.resize(n);
        for (auto& command : batch)
            CHECK(file.read(reinterpret_cast<char*>(&command), capturedCommandBytes));
        std::size_t refs = 0;
        for (const auto& c : batch) {
            CHECK(unsigned(c.x) < width && unsigned(c.y) < height && c.width > 0 && c.height > 0 &&
                unsigned(c.width) <= width - c.x && unsigned(c.height) <= height - c.y);
            CHECK(!c.Ordered_RLE() && !Is_Warp(c.mode) && !Is_Scene_Effect(c.mode) &&
                c.mode != SceneRasterMode::DepthAntialiasLine && c.mode != SceneRasterMode::Chrono);
            // Bound each four-copy index buffer to 16 MiB even for a damaged capture.
            refs += ((c.x + c.width - 1) / BinWidth - c.x / BinWidth + 1) *
                    ((c.y + c.height - 1) / GroupHeight - c.y / GroupHeight + 1);
            CHECK(refs <= 1024 * 1024);
        }
    }
    CHECK(file.peek() == EOF && file.eof());
    std::puts("mode,trial,commands,indices,samples,p50_us,p95_us,p99_us,process_cpu_us_per_run,parallel_batches");
    Output serial, parallel;
    Cursors scratch;
    const auto pivot = [](const Commands& batch) {
        const auto cut = Schedule::Cut(batch);
        return cut ? cut : unsigned(batch.size() / 2);
    };
    for (bool dense : {false, true}) {
        std::size_t count = 0, refs = 0;
        for (auto& batch : scenes) {
            if (dense) {
                const auto n = batch.size();
                batch.resize(4 * n);
                for (int i = 1; i < 4; ++i) std::copy_n(batch.begin(), n, batch.begin() + i * n);
            }
            for (bool init : {false, true}) {
                CHECK(Baseline(grid, batch, serial, init));
                CHECK(Partition(pair, grid, batch, init, parallel, scratch, pivot(batch)) == Outcome::Parallel);
                CHECK(Equal(serial, parallel));
            }
            count += batch.size();
            refs += serial.indices.size();
        }
        // Force both joins even for small or cold batches. This is an optimistic
        // comparison without a publication snapshot, lock or frame pacing.
        for (unsigned trial = 0; trial < 6; ++trial) {
            for (unsigned j = 0; j < 2; ++j) {
                const bool split = (trial + j) % 2 != 0;
                unsigned pos = 0;
                const auto run = [&] {
                    const auto& batch = scenes[pos++ % scenes.size()];
                    if (!split) return Baseline(grid, batch, serial, true);
                    return Partition(pair, grid, batch, true, parallel, scratch, pivot(batch)) == Outcome::Parallel;
                };
                constexpr unsigned samples = 600;
                CHECK(Measure(split ? "forced" : "serial", trial, unsigned(count / scenes.size()),
                    refs / scenes.size(), samples, run, split ? samples : 0));
            }
            CHECK(Equal(serial, parallel));
        }
    }
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--world") {
        if (!SetEnvironmentVariableW(L"YR_X64_GPU_PREPARE", L"2")) return 1;
        const auto expected = YR::Workers::AllowedHelpers() ? PreparationMode::BeforeLogic : PreparationMode::Disabled;
        return Mode() == expected && CheckPreparation() && CheckWorldGeometry() ? 0 : 1;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--bench-widths") return BenchmarkWidths() ? 0 : 1;
    Pair pair;
    if (argc == 3 && std::string_view(argv[1]) == "--replay") return Replay(pair, argv[2]) ? 0 : 1;
    if (argc == 2 && std::string_view(argv[1]) == "--bench") return Benchmark(pair) ? 0 : 1;
    if (argc == 2 && std::string_view(argv[1]) == "--profile") return Profile(pair) ? 0 : 1;
    if (argc != 1) {
        std::fputs("usage: yr_parallel_bins_check [--world | --bench | --bench-widths | --profile | --replay FILE]\n", stderr);
        return 2;
    }
    Pair serial(false);
    std::printf("worker=%d\n", pair.Enabled());
    return pair.Enabled() == Pair::Available() && CheckPreparation() && CheckWorldGeometry() && CursorSeparation() && MoveCheck() && EstimateCheck()
        && Scheduling(serial) && Scheduling(pair) && BalanceCheck(pair)
        && Verify(serial) && Verify(pair) ? 0 : 1;
}
