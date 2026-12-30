// SPDX-License-Identifier: GPL-3.0-or-later
#include "../display/building_preparation.h"
#include "ecs/parallel.h"
#include "ecs/building_view.h"
#include "ecs/building_parts.h"
#include "ecs/animation_draw.h"
#include <cstdio>
#include <climits>

using namespace YR::Display;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed at %d: %s\n",__LINE__,#x); return 1; } } while (0)

namespace {
// Force the final claim to stay in flight until after Run. No timing races,
// GPU, game executable or external art files required.
struct Controlled : BuildingTask {
    HANDLE entered{}, release{};
    bool reject{};
    mutable DWORD worker{};
    mutable unsigned control{};
    bool Compute(Result& out) const noexcept
    {
        control = _mm_getcsr();
        worker = GetCurrentThreadId();
        const bool ok = BuildingTask::Compute(out);
        if (entered) {
            SetEvent(entered);
            if (WaitForSingleObject(release, 5000) != WAIT_OBJECT_0) return false;
        }
        return ok && !reject;
    }
};

int CheckForward(ShadowShape body, const BuildingCast& source, const ShadowAtlas& atlas)
{
    // Block the worker after it has computed a real projection. The owner
    // must keep advancing, even when a clear invalidates that projection.
    struct Gate {
        HANDLE entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HANDLE finish = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ~Gate() { CloseHandle(finish); CloseHandle(entered); }
    } gate;
    CHECK(gate.entered && gate.finish);
    ForwardPreparation<Controlled> forward;
    auto privateBody = std::make_shared<BuildingSilhouette>(*body);
    const std::weak_ptr<const BuildingSilhouette> held = privateBody;
    const auto blocked = [&](Controlled& task) noexcept {
        task.Set(source, atlas, privateBody, {}, nullptr);
        task.entered = gate.entered;
        task.release = gate.finish;
    };
    const auto none = [](const Controlled&, BuildingProjection*) noexcept {};
    CHECK(!forward.Submit(0, blocked));
    {
        YR::Workers::Scope nested(_mm_getcsr());
        CHECK(!forward.Submit(1, blocked));
    }
    CHECK(forward.Submit(1, blocked) && forward.Active());
    privateBody.reset();
    CHECK(WaitForSingleObject(gate.entered, 5000) == WAIT_OBJECT_0);
    CHECK(!forward.TryConsume(none) && !forward.Submit(1, blocked));
    YR::ECS::RetireWorldViews();
    forward.Discard();
    CHECK(!forward.Active() && !forward.TryConsume(none) && !forward.Submit(1, blocked));
    CHECK(!held.expired());
    SetEvent(gate.finish);
    BuildingProjection expected;
    CHECK(source.Project(expected, *body, {}));
    const auto until = GetTickCount64() + 5000;
    for (unsigned attempt = 0; attempt != 2; ++attempt) {
        const auto fill = [&](Controlled& task) noexcept {
            task.Set(source, atlas, body, {}, nullptr);
            task.entered = task.release = nullptr;
            task.reject = attempt != 0;
        };
        while (!forward.Submit(1, fill)) { CHECK(GetTickCount64() < until); Sleep(1); }
        CHECK(held.expired());
        bool accepted = false;
        const auto round = _mm_getcsr() & _MM_ROUND_MASK;
        const auto inspect = [&](const Controlled& input, BuildingProjection* ready) noexcept {
            accepted = input.worker != GetCurrentThreadId() && (input.control & _MM_ROUND_MASK) == round &&
                !forward.TryConsume(none) && !forward.Submit(1, fill) &&
                (attempt ? !ready : ready && ready->x == expected.x && ready->y == expected.y &&
                    ready->width == expected.width && ready->height == expected.height && ready->mask == expected.mask);
        };
        while (!forward.TryConsume(inspect)) { CHECK(GetTickCount64() < until); Sleep(1); }
        CHECK(accepted && !forward.Active() && !forward.TryConsume(none));
    }
    forward.Drain();
    return 0;
}

int CheckBuildingParts()
{
    using namespace YR::ECS;
    struct Pixel { int X, Y; };
    const Pixel view{12, 40}, clip{24, 52};
    Pixel projected{31, 22};
    const auto pose = FrozenBuildingOrigin::Read(projected, view, clip, 13);
    projected = {0, 0};
    CHECK(pose.screenX == 43 && pose.screenY == 62);
    CHECK(pose.localX == 19 && pose.localY == 10);
    const AnimationDraw draw{{clip.X, clip.Y, 64, 48}, 15, 0, pose.localX, pose.localY, 830, 0};
    AnimationCommand last{};
    int emitted = 0;
    auto consume = [&](AnimationCommand cmd) { last = cmd; ++emitted; };
    draw.FrozenBody(true, -3, -24, pose.heightPixels, consume);
    CHECK(emitted == 1 && last.layer == AnimationLayer::Flat && last.depth == -42);
    CHECK(last.x + last.clip.x == pose.screenX && last.y + last.clip.y == pose.screenY - 3);
    CHECK(last.frame == 15 && last.brightness == 830);
    draw.FrozenBody(false, -3, -24, pose.heightPixels, consume);
    CHECK(emitted == 2 && last.layer == AnimationLayer::Upright && last.depth == -42);
    draw.FrozenBody(false, INT_MAX, 0, 0, consume);
    draw.FrozenBody(true, 0, INT_MIN, 1, consume);
    CHECK(emitted == 2);

    int reads = 0, stage = 8;
    auto current = [&] { ++reads; return stage; };
    using Turret = BuildingTurretPose;
    CHECK(Turret::Visible(false, false, false, 9, current) && !reads);
    CHECK(Turret::Visible(true, false, true, 9, current) && !reads);
    CHECK(!Turret::Visible(true, false, false, 9, current) && reads == 1);
    stage = 9;
    CHECK(Turret::Visible(true, false, false, 9, current));
    CHECK(!Turret::Visible(false, true, false, 9, current));
    stage = 0;
    CHECK(Turret::Visible(false, true, false, 9, current));
    CHECK(!Turret::Visible(true, true, false, 9, current) && reads == 5);
    const Turret turret{31, 259, true}, uncached{31, 259, false};
    CHECK(turret.Frame(0) == 0 && turret.Frame(8) == 3 && turret.Frame(300) == 259);
    CHECK(turret.Key(3) == (31 | (3 << 16)) && turret.Key(259) == -1 && uncached.Key(0) == -1);
    CHECK(turret.Key(0, 8) != turret.Key(0, 9) && turret.Key(0, 31) != turret.Key(1, 0));
    CHECK(!Turret::BarrelAhead(0) && Turret::BarrelAhead(1) && Turret::BarrelAhead(2) && !Turret::BarrelAhead(3));
    CHECK(!Turret::MixedBarrelAhead(3) && Turret::MixedBarrelAhead(4) &&
        Turret::MixedBarrelAhead(20) && !Turret::MixedBarrelAhead(21));
    return 0;
}

int CheckBuildingView()
{
    YR::ECS::BuildingView view;
    using Area = YR::ECS::BuildingArea;
    constexpr Area centre{-32, -25, 32, 25};
    // Deliberately not sorted by pixel position. The host's native slot order
    // controls overlapping shadows and mouse hits, including boundary points.
    struct Sample { int x, y; bool down; };
    std::array<Sample, 6> sample{{
        {32, 25, true}, {600, 0, true}, {-32, -25, true},
        {0, 0, false}, {45, 0, true}, {-810, 250, true}
    }};
    constexpr int count = 6;
    struct World { int X, Y, Z; } anchor{32, 10, 0};
    struct Pixel { int X, Y; } shadow{};
    unsigned projected{}, hits{}, shadowProjects{};
    auto run = [&](Area area, int stop = -1) {
        hits = 0;
        return view.Visit(area, count, [&](int i, int& x, int& y) {
            ++projected;
            x = sample[i].x;
            y = sample[i].y;
            return sample[i].down;
        }, [&](int i, int x, int y, YR::ECS::BuildingRenderOrigin& origin) {
            if (sample[i].down && area.Contains(x, y)) {
                hits = hits * 10 + i + 1;
                if (!i) {
                    const auto absolute = origin.Absolute(anchor, [&](World p) {
                        ++shadowProjects;
                        return Pixel{p.X, p.Y - p.Z};
                    });
                    shadow = {absolute.X - int(area.left), absolute.Y - int(area.top)};
                }
            }
            if (i == stop) view.Invalidate();
        });
    };
    CHECK(run(centre) == count && hits == 13 && projected == count);
    CHECK(shadowProjects == 1 && shadow.X == 64 && shadow.Y == 35);
    CHECK(run({0,-25,64,25}) == count && hits == 15 && projected == count);
    CHECK(shadowProjects == 1 && shadow.X == 32 && shadow.Y == 35);
    // Same selection pixel. A new render height or attachment changes the
    // shadow origin without invalidating the whole candidate rectangle.
    anchor.Z = 5;
    CHECK(run(centre) == count && shadowProjects == 2 && shadow.Y == 30);
    anchor.X = 31;
    CHECK(run(centre) == count && shadowProjects == 3 && shadow.X == 63);
    anchor.Y = 8;
    CHECK(run(centre) == count && shadowProjects == 4 && shadow.Y == 28);
    sample[2].down = false;
    CHECK(run(centre) == count && hits == 1 && projected == count);
    CHECK(run({-576,-425,576,425}) == count && hits == 15 && projected == 2 * count);
    CHECK(run({600,0,602,1}) == count && hits == 2 && projected == 2 * count);
    sample[3].down = true;
    view.Invalidate();
    CHECK(run(centre) == count && hits == 14 && projected == 3 * count);
    CHECK(run(centre, 0) == 1 && hits == 1);
    CHECK(run(centre, 3) == 4 && hits == 14);
    CHECK(run(centre) == count && hits == 14);
    CHECK(run({-830,240,-790,260}) == count && hits == 6);
    const auto before = projected;
    sample[5].x = 600; // A new world may have the same slot count and camera.
    YR::ECS::RetireWorldViews();
    CHECK(run({-830,240,-790,260}) == count && !hits && projected == before + count);
    CHECK(run(centre) == count);
    const auto shadowsBefore = shadowProjects;
    YR::ECS::RetireWorldViews();
    CHECK(run(centre) == count && shadowProjects == shadowsBefore + 1);
    view.Invalidate();
    CHECK(run(centre) == count && shadowProjects == shadowsBefore + 2);
    return 0;
}

int CheckParallel()
{
    using YR::ECS::ParallelFor;
    unsigned empty = 0;
    CHECK(ParallelFor(0, 1, [&](unsigned, unsigned) noexcept { ++empty; }) == 0 && !empty);
    unsigned single = 0;
    CHECK(ParallelFor(1, 0, [&](unsigned b, unsigned e) noexcept { single += e - b; }) == 0);
    CHECK(single == 1);
    std::array<std::atomic<unsigned>, 257> visits{};
    std::atomic<unsigned> bad{}, nested{}, mainCalls{};
    const DWORD owner = GetCurrentThreadId();
    const unsigned control = _mm_getcsr();
    const auto started = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(started);
    YR::ECS::WorkTotals totals;
    std::atomic<unsigned> offloaded{};
    const bool parallel = YR::Workers::SimulationLimit() != 0;
    const unsigned helpers = ParallelFor(unsigned(visits.size()), 17,
        [&](unsigned begin, unsigned end) noexcept {
            if (begin >= end || end > visits.size() || _mm_getcsr() != control) ++bad;
            if (GetCurrentThreadId() == owner) {
                ++mainCalls;
                if (!begin && parallel && WaitForSingleObject(started, 3000) != WAIT_OBJECT_0) ++bad;
            } else {
                offloaded += end - begin;
                SetEvent(started);
            }
            for (unsigned i = begin; i < end; ++i) ++visits[i];
            const unsigned inner = ParallelFor(7, 1,
                [&](unsigned b, unsigned e) noexcept { nested.fetch_add(e - b); });
            if (inner) ++bad;
        }, &totals);
    CloseHandle(started);
    CHECK(helpers == YR::Workers::SimulationLimit() && !bad && mainCalls);
    CHECK(totals.batches == 1 && totals.items == visits.size() && totals.submissions == helpers);
    CHECK(totals.assisted == unsigned(parallel) && totals.offloaded == offloaded);
    CHECK((offloaded != 0) == parallel);
    const unsigned ranges = helpers ? unsigned((visits.size() + 16) / 17) : 1;
    CHECK(nested == 7 * ranges && _mm_getcsr() == control);
    for (const auto& value : visits) CHECK(value == 1);
    // Exercise partition arithmetic at unsigned's edge without a large input.
    std::atomic<std::uint64_t> covered{};
    std::atomic<unsigned> edgeCalls{};
    ParallelFor(UINT_MAX, UINT_MAX - 1,
        [&](unsigned begin, unsigned end) noexcept {
            covered.fetch_add(std::uint64_t(end) - begin);
            ++edgeCalls;
        });
    CHECK(covered == UINT_MAX && edgeCalls == (helpers ? 2u : 1u));
    YR::ECS::DrainParallelWork();
    return 0;
}
int Run()
{
    PreparationBatch<Controlled, 8> batch;
    const auto started = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    const auto finish = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(started && finish);
    auto tower = std::make_shared<BuildingSilhouette>();
    auto wing = std::make_shared<BuildingSilhouette>();
    std::array<unsigned char, 48 * 90> image;
    image.fill(1);
    CHECK(tower->Read(48, 90, -24, -78, 2, 2, image, false));
    CHECK(wing->Read(14, 18, -7, -18, 1, 1, image, false));
    ShadowShape body = tower, attachment = wing;
    tower.reset();
    wing.reset();
    auto pixels = std::make_shared<std::vector<unsigned char>>(image.size(), 0);
    for (unsigned i = 0; i < pixels->size(); ++i)
        if (i % 13) (*pixels)[i] = static_cast<unsigned char>(90 - i / 48);
    const BuildingDepth depth{-24, -78, 48, 90, pixels->data()};
    CHECK(CheckForward(body, {depth, 365}, pixels) == 0);
    const BuildingPart part{attachment.get(), 27, -32};
    const std::weak_ptr<const BuildingSilhouette> pinned = attachment;
    const std::weak_ptr<const std::vector<unsigned char>> pinnedDepth = pixels;
    CHECK(batch.Open() && !batch.Open());
    batch.Append().Set({depth, 360}, pixels, body, {&part, 1}, &attachment);
    batch.Cancel();
    CHECK(batch.Open());

    std::array<BuildingProjection, 8> reference;
    for (unsigned i = 0; i < reference.size(); ++i) {
        const BuildingCast source{i % 4 ? depth : BuildingDepth{}, int(240 + i * 120),
                                  int(i % 4), i >= 5 ? 4 : -1};
        const auto pieces = i % 2 ? std::span(&part, 1) : std::span<const BuildingPart>{};
        CHECK(source.Project(reference[i], *body, pieces));
        auto& job = batch.Append();
        job.Set(source, pixels, body, pieces, &attachment);
        if (i == 7) {
            job.entered = started;
            job.release = finish;
        }
    }
    CHECK(batch.Full());
    // Simulate pose eviction followed by release of the map's depth atlas.
    pixels.reset();
    body.reset();
    attachment.reset();
    CHECK(!pinned.expired() && !pinnedDepth.expired());
    unsigned seen = 0;
    bool equal = true, reached = false;
    const DWORD owner = GetCurrentThreadId();
    const auto stats = batch.Run(1, 3, [&](unsigned i, const Controlled& input, BuildingProjection* ready) noexcept {
        if (i == 3) reached = WaitForSingleObject(started, 5000) == WAIT_OBJECT_0;
        BuildingProjection local;
        if (ready) std::swap(local, *ready);
        else if (!input.BuildingTask::Compute(local)) equal = false;
        const auto& expected = reference[i];
        equal &= GetCurrentThreadId() == owner && !(seen & (1u << i)) &&
            local.x == expected.x && local.y == expected.y && local.width == expected.width &&
            local.height == expected.height && local.mask == expected.mask;
        seen |= 1u << i;
    });
    const bool protectedSlot = !batch.Open() && !pinned.expired() && !pinnedDepth.expired();
    SetEvent(finish);
    batch.Drain();
    CloseHandle(finish);
    CloseHandle(started);
    CHECK(reached && equal && seen == 255 && protectedSlot);
    CHECK(stats.workers == 1 && stats.ready == 6 && stats.late == 1);
    CHECK(pinned.expired() && pinnedDepth.expired());
    CHECK(batch.Open());
    batch.Append();
    bool serial = false;
    const auto one = batch.Run(4, 0, [&](unsigned i, const Controlled&, BuildingProjection* value) noexcept {
        serial = i == 0 && !value;
    });
    CHECK(serial && one.workers == 0 && one.ready == 0 && one.late == 0);
    CHECK(batch.Open());
    batch.Append();
    batch.Append();
    unsigned calls = 0;
    const auto off = batch.Run(0, 0, [&](unsigned, const Controlled&, BuildingProjection*) noexcept { ++calls; });
    CHECK(calls == 2 && !off.workers);
    return 0;
}
} // namespace

int main()
{
    // Dedicated check process only. Both clients must share the four-helper cap.
    SetEnvironmentVariableW(L"YR_X64_ECS_WORKERS", L"4");
    SetEnvironmentVariableW(L"YR_X64_RENDER_WORKERS", L"1");
    const unsigned state = _mm_getcsr();
    _mm_setcsr((state & ~_MM_ROUND_MASK) | _MM_ROUND_TOWARD_ZERO);
    int result = CheckBuildingParts();
    if (!result) result = CheckBuildingView();
    if (!result) result = CheckParallel();
    if (!result && YR::Workers::RenderLimit()) result = Run();
    YR::ECS::ShutdownParallelWork();
    if (!YR::Workers::ShutdownWorkers()) result = 1;
    _mm_setcsr(state);
    return result;
}
