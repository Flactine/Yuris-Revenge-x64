// SPDX-License-Identifier: GPL-3.0-or-later
#include "../display/building_preparation.h"
#include "ecs/parallel.h"
#include "ecs/building_view.h"
#include "ecs/building_parts.h"
#include "ecs/animation_draw.h"
#include <cstdio>
#include <climits>
#include <cstring>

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
    CHECK(run({-576,-425,576,425}) == count && hits == 15 && projected == count && shadowProjects == 4);
    CHECK(run({600,0,602,1}) == count && hits == 2 && projected == count);
    sample[3].down = true;
    view.Invalidate();
    CHECK(run(centre) == count && hits == 14 && projected == 2 * count);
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

int CheckEarlyBuildingOrigins()
{
    using namespace YR::ECS;
    BuildingView view;
    struct World { int X, Y, Z; };
    struct Pixel { int X, Y; };
    struct Project {
        struct Site { int ID, x, y; bool down, native; };
        BuildingView& view;
        BuildingArea area{-32, -32, 32, 32};
        std::array<Site, 5> sites{{{1, 0, 0, true, true}, {2, 100, 0, true, true},
            {3, 2, 0, true, false}, {4, 3, 0, false, true}, {5, 5000, 0, true, true}}};
        int samples{}, origins{};
        bool enabled{true};
        int Count() const { return int(sites.size()); }
        const Site* operator[](int i) const { return &sites[i]; }
        bool operator()(int i, int& x, int& y, BuildingRenderOrigin* origin = nullptr) {
            ++samples;
            const auto& site = sites[i];
            view.RememberSlot(site.ID, i, site.down && !site.native);
            x = site.x; y = site.y;
            if (origin && enabled && site.down && site.native && area.Contains(x, y))
                origin->Absolute(World{x - 128, y - 128, 0}, [&](World at) {
                    ++origins;
                    return Pixel{at.X - at.Y, (at.X + at.Y) / 2};
                });
            return site.down;
        }
    } project{view};
    const auto more = [] { return true; };
    // Ordinary serial collection must never invoke the preparation hook.
    CHECK(view.Visit(project.area, project.Count(), project, [](int, int, int, auto&) {}) == 5);
    CHECK(project.samples == 5 && !project.origins);
    view.Invalidate();
    CHECK(view.Prepare(project.area, project.Count(), project, more) == 5);
    CHECK(project.samples == 10 && project.origins == 1);
    bool correct = true;
    CHECK(view.Visit(project.area, project.Count(), project, [&](int i, int, int, auto& origin) {
        correct &= origin.ready == (i == 0);
        if (i == 0) {
            int late{};
            const auto at = origin.Absolute(World{-128, -128, 0}, [&](World) { ++late; return Pixel{}; });
            correct &= !late && at.X == 0 && at.Y == -128;
            origin.Absolute(World{-128, -128, 1}, [&](World) { ++late; return Pixel{1, 2}; });
            correct &= late == 1; // The real render anchor always wins.
        }
    }) == 5 && correct && project.samples == 10);
    CHECK(!view.Prepare(project.area, project.Count(), project, more) && project.origins == 1);
    project.sites[0].x = 4;
    view.PositionChanged(project, project[0]);
    CHECK(view.Prepare(project.area, project.Count(), project, more) == 5);
    CHECK(project.samples == 11 && project.origins == 2);
    project.enabled = false;
    view.Invalidate();
    CHECK(view.Prepare(project.area, project.Count(), project, more) == 5 && project.origins == 2);
    CHECK(view.Visit(project.area, project.Count(), project, [&](int, int, int, auto& origin) {
        correct &= !origin.ready;
    }) == 5 && correct);
    project.enabled = true;
    RetireWorldViews();
    CHECK(view.Prepare(project.area, project.Count(), project, more) == 5 && project.origins == 3);
    std::puts("PASS early building origins: exact candidate, native/placed/shadow gate, serial exclusion, dirty row, live anchor and retirement.");
    return 0;
}

int CheckEarlyBuildingView()
{
    using namespace YR::ECS;
    BuildingView view;
    constexpr int count = 137;
    constexpr BuildingArea area{-32, -48, 32, 48};
    std::array<int, count> visits{};
    std::array<int, count> slots{};
    int budget = 1, picks = 0;
    auto more = [&] { return budget-- > 0; };
    auto project = [&](int slot, int& x, int& y) {
        ++visits[slot];
        x = (slot % 11 == 0) ? 5000 : slot % 17;
        y = 10;
        return slot % 7 != 0;
    };
    const auto pick = [&](int slot, int, int, BuildingRenderOrigin&) { slots[picks++] = slot; };
    CHECK(view.Prepare(area, count, project, more) == 64 && budget == -1);
    CHECK(visits[0] == 1 && visits[63] == 1 && visits[64] == 0 && !picks);
    // A second overlap may continue a previously partial prefix. The last
    // nine rows still belong to the normal drawing walk.
    budget = 1;
    CHECK(view.Prepare(area, count, project, more) == 64 && budget == -1);
    CHECK(visits[64] == 1 && visits[127] == 1 && visits[128] == 0 && !picks);
    CHECK(view.Visit(area, count, project, pick) == count);
    int seen{};
    for (int i = 0; i < count; ++i) {
        CHECK(visits[i] == 1);
        if (i % 7 && i % 11) CHECK(slots[seen++] == i);
    }
    CHECK(seen == picks);
    budget = 7;
    CHECK(view.Prepare(area, count, project, more) == 0 && budget == 7);
    // A completed job must not evict a usable camera even after a jump.
    constexpr BuildingArea jumped{4980,-48,5020,48};
    budget = 0;
    CHECK(view.Prepare(jumped, count, project, more) == 0);
    picks = 0;
    CHECK(view.Visit(area, count, project, pick) == count && picks == seen && visits[0] == 1);
    budget = 3;
    CHECK(view.Prepare(jumped, count, project, more) == count && budget == 0);
    picks = 0;
    CHECK(view.Visit(jumped, count, project, pick) == count && slots[0] == 11 && visits[0] == 1);
    // A new viewport reuses absolute positions. A new world or native count cannot.
    picks = 0;
    CHECK(view.Visit(area, count, project, pick) == count && picks == seen && visits[0] == 1);
    view.Invalidate();
    budget = 1;
    CHECK(view.Prepare(area, count, project, more) == 64);
    RetireWorldViews();
    picks = 0;
    CHECK(view.Visit(area, count, project, pick) == count && picks == seen && visits[0] == 3);
    view.Invalidate();
    budget = 1;
    CHECK(view.Prepare(area, count, project, more) == 64);
    picks = 0;
    CHECK(view.Visit(area, count - 1, project, pick) == count - 1 && visits[0] == 5);
    // Invalidation in the prefix and suffix resumes at the correct native
    // ordinal. Nested preparation never replaces the list being submitted.
    for (const int stop : {3, 65}) {
        view.Invalidate();
        budget = 1;
        CHECK(view.Prepare(area, count, project, more) == 64);
        bool nestedSafe = false;
        const auto consumed = view.Visit(area, count, project, [&](int i, int, int, auto&) {
            if (i == stop) {
                budget = 2;
                nestedSafe = !view.Prepare(jumped, count, project, more) && budget == 2;
                view.Invalidate();
            }
        });
        CHECK(nestedSafe && consumed == stop + 1);
    }
    budget = 10;
    CHECK(!view.Prepare(area, 0, project, more) && !view.Prepare(area, 65537, project, more) && budget == 10);
    CHECK(view.Prepare(area, count, [&](int slot, int& x, int& y) {
        if (slot == 3) view.Invalidate();
        return project(slot, x, y);
    }, more) == 0);
    const int first = visits[0];
    picks = 0;
    CHECK(view.Visit(area, count, project, pick) == count && visits[0] == first + 1 && picks == seen);
    std::puts("PASS building prefix, native ordering, exact projection counts, camera, world and mutation.");
    return 0;
}

int CheckBuildingPages()
{
    using namespace YR::ECS;
    BuildingView view;
    // Pages alternate between wholly included, clipped, empty and far away.
    // The last partial page exercises bit 63 and allocation boundaries too.
    constexpr int count = 5 * 64 + 3;
    constexpr BuildingArea left{-4100, -20, -3900, 120}, right{3900, -20, 4100, 120};
    constexpr BuildingArea all{-8000, -3000, 8000, 3000}, none{12000, 0, 13000, 100};
    constexpr BuildingArea zoom{-4020, 21, -3995, 33};
    int calls{}, offset{};
    const auto placed = [](int i) { return (i / 64) % 4 != 2 && i % 13 != 0; };
    const auto x = [&](int i) {
        const int page = (i / 64) % 4;
        return offset + (page == 3 || (page == 1 && (i & 1)) ? 4000 : -4000) + i % 64;
    };
    auto project = [&](int i, int& px, int& py) {
        ++calls;
        px = x(i);
        py = i % 64;
        return placed(i);
    };
    const auto matches = [&](BuildingArea area) {
        int expected{}, last = -1;
        bool ordered = true;
        const auto advance = [&] {
            while (expected < count && (!placed(expected) || !area.Contains(x(expected), expected % 64))) ++expected;
        };
        advance();
        const auto walked = view.Visit(area, count, project, [&](int slot, int px, int py, auto&) {
            ordered &= slot > last && placed(slot) && px == x(slot) && py == slot % 64;
            last = slot;
            if (area.Contains(px, py)) {
                ordered &= slot == expected;
                ++expected;
                advance();
            }
        });
        return walked == count && ordered && expected == count;
    };
    int budget = 2;
    auto more = [&] { return budget-- > 0; };
    CHECK(view.Prepare(left, count, project, more) == 128 && calls == 128);
    budget = 1;
    CHECK(view.Prepare(right, count, project, more) == 64 && calls == 128);
    CHECK(matches(right) && calls == count);
    for (const auto area : {left, right, none, all, zoom, right, left, none, right}) {
        budget = 3;
        view.Prepare(area, count, project, more);
        CHECK(matches(area) && calls == count);
    }
    // Zoom back in. The old whole-map selection must no longer submit the
    // other half of the map to live building, visibility and ownership checks.
    CHECK(matches(all));
    int submitted{}, outside{};
    CHECK(view.Visit(zoom, count, project, [&](int, int px, int, auto&) {
        ++submitted;
        if (px > 0) ++outside;
    }) == count && submitted && !outside && calls == count);
    CHECK(!view.Visit({INT64_MIN, -1, INT64_MAX, 1}, count, project, [](auto...) {}));
    // Stop within a re-filtered page, then after a previously prepared page.
    // Invalidated origins and pending pages must not leak into either retry.
    for (const int stop : {63, 64, 127, 192, 255, 322}) {
        CHECK(matches(none));
        budget = stop & 1 ? 6 : 1;
        view.Prepare(all, count, project, more);
        bool reached = false;
        const int consumed = view.Visit(all, count, project, [&](int slot, int, int, auto&) {
            if (slot == stop) {
                reached = true;
                if (stop == 127) RetireWorldViews();
                else view.Invalidate();
            }
        });
        CHECK(reached && consumed == stop + 1);
        const auto before = calls;
        offset += 3;
        CHECK(matches(left) && calls == before + count);
    }
    for (const int n : {1, 63, 64, 65, 65535, 65536}) {
        BuildingView limit;
        int projected{}, last = -1;
        const auto lastOnly = [&](int i, int& px, int& py) {
            ++projected;
            px = i + 1 == n ? 4000 : -4000;
            py = 10;
            return true;
        };
        CHECK(limit.Prepare(left, n, lastOnly, [] { return true; }) == n);
        CHECK(limit.Visit(right, n, lastOnly, [&](int i, int, int, auto&) {
            last = last == -1 ? i : -2;
        }) == n && projected == n && last == n - 1);
    }
    std::puts("PASS unchanged absolute building pixels through pan, zoom, partial cameras, empty pages, callbacks and 65536 slots.");
    return 0;
}

int CheckBuildingEvents()
{
    using namespace YR::ECS;
    struct Site { int ID, x, y; bool down; };
    struct List {
        int count{};
        std::array<Site, 256> slots{};
        int Count() const { return count; }
        const Site* operator[](int i) const { return &slots[i]; }
    } list;
    BuildingView view;
    int calls{};
    auto project = [&](int i, int& x, int& y) {
        ++calls;
        const auto& site = list.slots.at(i);
        view.RememberSlot(site.ID, i);
        x = site.x;
        y = site.y;
        return site.down;
    };
    const auto append = [&](Site site) {
        const int slot = list.count++;
        list.slots[slot] = site;
        view.SlotsChanged(slot, slot, list.count);
    };
    const auto erase = [&](int i) {
        --list.count;
        for (int n = i; n < list.count; ++n) list.slots[n] = list.slots[n + 1];
        view.SlotsChanged(i, list.count + 1, list.count);
    };
    const auto move = [&](int i, int x) {
        list.slots[i].x = x;
        view.PositionChanged(list, list[i]);
    };
    constexpr BuildingArea area{-50, -10, 50, 10};
    const auto compare = [&](BuildingArea camera) {
        bool ok = true;
        int next{}, last = -1;
        const auto advance = [&] {
            while (next < list.count && (!list[next]->down || !camera.Contains(list[next]->x, list[next]->y))) ++next;
        };
        advance();
        const int consumed = view.Visit(camera, list.count, project, [&](int i, int x, int y, auto&) {
            ok &= i > last && i < list.count && list[i]->x == x && list[i]->y == y && list[i]->down;
            last = i;
            if (camera.Contains(x, y)) {
                ok &= i == next;
                ++next;
                advance();
            }
        });
        return ok && consumed == list.count && next == list.count;
    };
    // The empty middle page must retain its predecessor when a new row
    // moves into the camera, and again when that row leaves it.
    for (int i = 0; i < 130; ++i) append({i, i / 64 == 1 ? 5000 : 0, 0, true});
    CHECK(compare(area) && calls == 130);
    append({130, 1, 0, false});
    CHECK(compare(area) && calls == 131);
    list.slots[130].down = true;
    move(130, 3);
    move(130, 4);
    move(64, 4);
    move(127, 5);
    CHECK(compare(area) && calls == 134);
    move(64, 5000);
    move(127, 5000);
    CHECK(compare(area) && calls == 136);
    move(63, 10);
    move(129, 15);
    erase(126);
    append({131, 2, 0, true});
    // Recompute slot 63 and the five displaced rows, despite identical counts.
    CHECK(compare(area) && calls == 142);
    erase(130);
    CHECK(compare(area) && calls == 142);
    erase(128);
    CHECK(compare(area) && calls == 143);
    erase(128);
    CHECK(compare(area) && calls == 143);
    append({132, 1, 0, true});
    CHECK(compare(area) && calls == 144);
    move(0, 1);
    move(128, -1);
    int budget = 1;
    CHECK(view.Prepare(area, list.count, project, [&] { return budget-- > 0; }) == 64 && calls == 145);
    CHECK(compare({4990, -10, 5050, 10}) && calls == 146);
    CHECK(compare(area) && calls == 146);

    // Force an ordinal hint collision. A different live object cannot
    // borrow the displaced hint or leave its old position in the cache.
    append({256, 0, 0, true});
    CHECK(compare(area) && calls == 147);
    move(0, 9000);
    CHECK(compare(area) && calls == 147 + list.count);

    // Slot edits inside an actual visitor must resume at the next ordinal.
    const int before = calls;
    const int done = view.Visit(area, list.count, project, [&](int i, int, int, auto&) {
        if (i == 2) move(3, 9999);
    });
    CHECK(done == 3 && compare(area) && calls == before + list.count);

    // Compare every projection against native order across multiple edits,
    // camera changes, ID reuse, limited preparation and lifetime changes.
    std::uint32_t state = 0x952e9ad1u;
    const auto random = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
    for (int step = 0; step < 4096; ++step) {
        const int edits = 1 + int(random() % 4);
        for (int n = 0; n < edits; ++n) {
            const int i = int(random() % list.count);
            const auto op = random() % 6;
            if (!op && list.count > 1) erase(i);
            else if (op == 1 && list.count < 256) append({int(random()), int(random() % 300), 0, true});
            else {
                if (op == 2) list.slots[i].down = !list.slots[i].down;
                move(i, int(random() % 6001) - 1000);
            }
        }
        if (!(step % 257)) RetireWorldViews();
        budget = int(random() % 4);
        view.Prepare(area, list.count, project, [&] { return budget-- > 0; });
        if (!(step % 5)) move(int(random() % list.count), 0);
        const int shift = int(random() % 5000);
        CHECK(compare({shift - 256, -10, shift + 256, 10}) && compare(area));
    }
    std::puts("PASS exact building edit counts, stable prefix, dirty rows, hint collision, callback and 4096 camera/edit batches.");
    return 0;
}

int CheckBuildingProbe()
{
    using namespace YR::ECS;
    BuildingView view;
    constexpr int count = 4097;
    constexpr BuildingArea camera{0, 0, 128, 72};
    constexpr BuildingArea required{0, 0, 128, 87};
    constexpr BuildingArea jumped{0, 5000, 128, 5072};
    int budget = 1, samples{}, checks{};
    auto project = [&](int i, int& x, int& y) {
        ++samples;
        view.RememberSlot(i, i, i == 2048 || i == 4095);
        x = 64;
        y = i == 0 || i == 63 || i == 4096 ? 87 : 5000;
        return i != 4095;
    };
    auto miss = [&](int, auto&) { ++checks; return false; };
    CHECK(view.Probe(required, count, miss) == 0 && !checks);
    CHECK(view.Prepare(camera, count, project, [&] { return budget-- > 0; }) == 64);
    CHECK(view.Probe(required, count, miss) == 64 && checks == 2 && samples == 64);
    CHECK(view.Probe(jumped, count, miss) == 0 && checks == 2);
    CHECK(view.Prepare(camera, count, project, [] { return true; }) == count - 64 && samples == count);
    checks = 0;
    std::array<int, 4> visited{};
    auto record = [&](int i, auto&) {
        if (checks < int(visited.size())) visited[checks] = i;
        ++checks;
        return false;
    };
    CHECK(view.Probe(required, count, record) == count && checks == 4 && samples == count);
    CHECK((visited == std::array<int, 4>{0, 63, 2048, 4096}));
    // No virtual offscreen exception should make the custom site selectable.
    int picks{};
    CHECK(view.Visit(camera, count, project, [&](int, int, int, auto&) { ++picks; }) == count && picks == 3);
    checks = 0;
    CHECK(view.Probe(required, count, [&](int i, auto&) { ++checks; return i == 63; }) < 0 && checks == 2);
    bool nestedSafe{};
    CHECK(view.Probe(required, count, [&](int i, auto&) {
        if (i == 2048) {
            nestedSafe = !view.Probe(required, count, miss);
            view.Invalidate();
        }
        return false;
    }) == 2049 && nestedSafe && checks == 2);
    CHECK(!view.Probe(required, count, miss));
    CHECK(view.Prepare(camera, count, project, [] { return true; }) == count);
    RetireWorldViews();
    CHECK(!view.Probe(required, count, miss));
    std::puts("PASS redraw probe covered 4097 slots with four live checks, separate custom origins, suffix, early return and retirement.");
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

int main(int argc, char** argv)
{
    if (argc == 2 && !std::strcmp(argv[1], "--building-view")) {
        auto result = CheckBuildingView();
        if (!result) result = CheckEarlyBuildingOrigins();
        if (!result) result = CheckEarlyBuildingView();
        if (!result) result = CheckBuildingPages();
        if (!result) result = CheckBuildingEvents();
        return result ? result : CheckBuildingProbe();
    }
    if (argc != 1) return 2;
    // Dedicated check process only. Both clients must share the four-helper cap.
    SetEnvironmentVariableW(L"YR_X64_ECS_WORKERS", L"4");
    SetEnvironmentVariableW(L"YR_X64_RENDER_WORKERS", L"1");
    const unsigned state = _mm_getcsr();
    _mm_setcsr((state & ~_MM_ROUND_MASK) | _MM_ROUND_TOWARD_ZERO);
    int result = CheckBuildingParts();
    if (!result) result = CheckBuildingView();
    if (!result) result = CheckEarlyBuildingOrigins();
    if (!result) result = CheckEarlyBuildingView();
    if (!result) result = CheckBuildingPages();
    if (!result) result = CheckBuildingEvents();
    if (!result) result = CheckBuildingProbe();
    if (!result) result = CheckParallel();
    if (!result && YR::Workers::RenderLimit()) result = Run();
    YR::ECS::ShutdownParallelWork();
    if (!YR::Workers::ShutdownWorkers()) result = 1;
    _mm_setcsr(state);
    return result;
}
