// SPDX-License-Identifier: GPL-3.0-or-later
#include "world_frame_lifetime.h"
#include "../display/window_resource.h"
#include "../display/render_pass.h"
#include <cstdio>
#include <memory>
#include <thread>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (false)

namespace {
using namespace YR::Display::SpriteDetail;

int CheckReturns()
{
    WorldPublication scene, other;
    WorldFlight slot, another;
    CHECK(!slot.Acquire(scene, 0) && !scene.Detached());
    CHECK(slot.Acquire(scene, 31));
    const auto first = slot.Ticket();
    CHECK(first && scene.Holds(first) && !slot.Acquire(scene, 31) && !another.Acquire(scene, 32));
    CHECK(!slot.Begin({}, true) && slot.Begin(first, true) && !slot.Begin(first, true));
    CHECK(slot.Release(scene, first, true, true) == WorldReturn::Ignored);
    slot.Finish(true);
    slot.Finish(false);
    CHECK(slot.Release(other, first, true, true) == WorldReturn::Ignored && scene.Holds(first));
    CHECK(slot.Release(scene, first, true, true) == WorldReturn::Confirmed);
    CHECK(!scene.Detached() && slot.Free() && !slot.Revoked());
    CHECK(slot.Release(scene, first, true, true) == WorldReturn::Ignored);

    // Same dimensions, attempt and owner. The detached stream can never be
    // returned to B, even if A completes while B is already detached.
    CHECK(slot.Acquire(scene, 31));
    const auto old = slot.Ticket();
    CHECK(old != first && !slot.Begin(first, true) && slot.Begin(old, true));
    const auto version = scene.Version();
    scene.Replace();
    CHECK(scene.Version() != version && !scene.Holds(old));
    CHECK(another.Acquire(scene, 31));
    const auto next = another.Ticket();
    CHECK(next != old && scene.Holds(next));
    slot.Finish(true);
    CHECK(slot.Release(scene, old, true, true) == WorldReturn::Superseded && scene.Holds(next));
    CHECK(another.Release(scene, old, true, true) == WorldReturn::Ignored);
    CHECK(another.Release(scene, next, true, true) == WorldReturn::Retry);

    // A refused target, partial submission, owner reset or failed post-check
    // returns the original data for retry but never seeds a new delta.
    for (unsigned mode = 0; mode != 5; ++mode) {
        CHECK(slot.Acquire(scene, 47));
        const auto ticket = slot.Ticket();
        if (mode == 1) slot.Revoke();
        CHECK(slot.Begin(ticket, mode != 0) == (mode >= 2));
        if (mode == 2) slot.Revoke();
        slot.Finish(mode != 3);
        CHECK(slot.Release(scene, ticket, true, mode != 4) == WorldReturn::Retry);
        CHECK(slot.Free() && !slot.Revoked() && !scene.Detached());
    }

    CHECK(slot.Acquire(scene, 51));
    const auto changed = scene.Version();
    CHECK(slot.Release(scene, slot.Ticket(), false, false) == WorldReturn::Superseded);
    CHECK(scene.Version() != changed && !scene.Detached());

    // Map disposal also invalidates scenes without any extension subscribers.
    CHECK(slot.Acquire(scene, 55));
    const auto last = slot.Ticket();
    CHECK(slot.Begin(last, true));
    YR::ECS::RetireWorldViews();
    CHECK(!scene.Current() && !scene.Holds(last));
    slot.Finish(true);
    CHECK(slot.Release(scene, last, true, true) == WorldReturn::Superseded);
    CHECK(!slot.Acquire(scene, 55));
    scene.Replace();
    CHECK(slot.Acquire(scene, 55));
    CHECK(slot.Release(scene, slot.Ticket(), true, false) == WorldReturn::Retry);
    return 0;
}

struct Probe {
    int& destroyed;
    bool& wrongThread;
    std::thread::id owner = std::this_thread::get_id();
    Probe(int& count, bool& wrong) : destroyed(count), wrongThread(wrong) {}
    ~Probe() { ++destroyed; wrongThread |= std::this_thread::get_id() != owner; }
};

int CheckResourceOwner()
{
    using YR::Display::RenderDevicePublication;
    RenderDevicePublication first, replacement;
    first.Publish(true, false);
    const auto stamp = first.Generation();
    CHECK(stamp && RenderDevicePublication::Read().generation == stamp);
    replacement.Publish(false, true);
    first.Revoke();
    first.Revoke();
    CHECK(!first.Generation() && replacement.Generation() != stamp &&
        replacement.Generation() == RenderDevicePublication::Read().generation);
    replacement.Revoke();
    CHECK(!RenderDevicePublication::Read().generation);
    using Resource = YR::Display::WindowResource<Probe>;
    int destroyed{};
    bool wrongThread{};
    auto probe = std::make_unique<Probe>(destroyed, wrongThread);
    auto misplaced = std::make_unique<Resource>();
    CHECK(misplaced->Adopt(probe) && !probe && *misplaced);
    Resource live;
    probe = std::make_unique<Probe>(destroyed, wrongThread);
    CHECK(live.Adopt(probe));
    std::thread([handle = std::move(misplaced)]() mutable { handle.reset(); }).join();
    CHECK(!destroyed);
    Resource::Collect();
    CHECK(destroyed == 1 && live);
    live.Detach().reset();
    CHECK(destroyed == 2 && !live && !wrongThread);
    Resource::Collect();
    Resource survivor;
    bool adopted{};
    std::thread([&] {
        auto one = std::make_unique<Probe>(destroyed, wrongThread);
        adopted = survivor.Adopt(one);
    }).join();
    CHECK(adopted && destroyed == 3 && !wrongThread);
    return 0;
}
} // namespace

int main()
{
    CHECK(CheckReturns() == 0);
    CHECK(CheckResourceOwner() == 0);
    return 0;
}
