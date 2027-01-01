// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdio>
#include "msanim.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_actor_commands.h"
#include "game/gpu_world_frame.h"
#include "game/ecs/visible_draw.h"
#include "task_workers.h"

namespace YR::Display {

// The native frame guard is above these fixtures. Acquire a test device only
// during command generation and restore the windowless capture before publish.
// The hidden-window cross-tick fixture covers the production guard itself.
class ActorTestCapture {
    const ProducerCapture saved = SpriteDetail::batch.capture;
    bool acquired{};
public:
    static ProducerCapture Device() { return {ECS::WorldLifetime(), 42}; }
    explicit ActorTestCapture(bool enable)
    {
        if (!enable || collectingActorCommands || !SpriteDetail::actorCommands) return;
        acquired = SpriteDetail::actorCommands->Begin(Device());
        if (acquired) {
            SpriteDetail::batch.capture = Device();
            collectingActorCommands = true;
        }
    }
    ~ActorTestCapture()
    {
        if (!acquired) return;
        SpriteDetail::actorCommands->End();
        collectingActorCommands = false;
        SpriteDetail::batch.capture = saved;
    }
    ActorTestCapture(const ActorTestCapture&) = delete;
    explicit operator bool() const { return acquired; }
};

// Distinct frame indices, asymmetric origins and runs crossing the left clip.
struct ActorMarkerShapes {
    SHPFile file{};
    SHPFrame extra[20]{};
    unsigned char data[21][4][8]{};

    explicit ActorMarkerShapes(bool rle)
    {
        file.Count = 21;
        file.Width = 10;
        file.Height = 6;
        for (int i = 0; i < file.Count; ++i) {
            auto& frame = i ? extra[i - 1] : file.Frames[0];
            frame.Left = 2;
            frame.Top = 1;
            frame.Width = 6;
            frame.Height = 4;
            frame.Flags = rle ? 3 : 1;
            frame.Offset = int(reinterpret_cast<char*>(data[i]) - reinterpret_cast<char*>(&file));
            auto* out = &data[i][0][0];
            for (int y = 0; y < 4; ++y) {
                const unsigned char ink = 1 + i + y;
                if (rle) {
                    *out++ = 8;
                    *out++ = 0;
                }
                *out++ = ink;
                *out++ = 0;
                *out++ = rle ? 2 : 0;
                *out++ = ink;
                *out++ = ink;
                *out++ = ink;
            }
        }
    }
};

// A 6x4 visible Z plane in a tight or offset image. Padding and negative
// samples make a stale, shifted or incorrectly packed source detectable.
struct ActorDepthShape {
    SHPFile file{};
    signed char samples[4 * 9]{};

    void Fill(int width, int left, int seed)
    {
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Width = file.Width = width;
        frame.Height = file.Height = 4;
        frame.Left = left;
        frame.Flags = 1;
        frame.Offset = int(reinterpret_cast<char*>(samples) - reinterpret_cast<char*>(&file));
        for (int i = 0; i < width * 4; ++i) samples[i] = static_cast<signed char>((i * 37 + seed) % 256 - 128);
    }
};

// Use the game's bounded pool for the combined world + foreground check.
// No actor, frame slot, publication, surface lock or advance callback is
// visible to the worker. The device context has exactly one user at a time.
template<class Render>
struct ActorRasterJob {
    Render& render;
    SpriteRasterInput input{};
    DWORD owner = GetCurrentThreadId();
    unsigned control = _mm_getcsr();
    bool ok{};

    static void CALLBACK Run(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept
    {
        auto& job = *static_cast<ActorRasterJob*>(context);
        Workers::Scope scope(job.control);
        if (job.owner == GetCurrentThreadId() || ECS::activeActorDraw || ECS::visibleDrawInput) return;
        try { job.ok = job.render(job.input) != nullptr; }
        catch (...) { job.ok = false; }
    }
};

// Consume a real production publication after releasing the source surface
// and mutating the simulation. The fixtures compare the result against
// pixels recorded *before* the change, then check the returned CPU replay.
template<class Advance, class Render>
bool ReplayActorFrame(Surface& surface, const SpriteRasterInput& input, Advance advance, Render render)
{
    using namespace SpriteDetail;
    const bool offload = published.actors.Has(ECS::ActorPass::PostEffect) ||
        published.actors.Has(ECS::ActorPass::BattleCanvas) || published.actors.Has(ECS::ActorPass::Projectile) ||
        published.actors.Has(ECS::ActorPass::Debris) || published.actors.Has(ECS::ActorPass::Wave) ||
        (published.actors.Has(ECS::ActorPass::Body) && published.actors.Has(ECS::ActorPass::Status)) ||
        (published.actors.Has(ECS::ActorPass::Animation) && published.actors.Has(ECS::ActorPass::Particle));
    const auto saved = published.changes;
    published.changes = {1}; // The window assigns the attempt at paint.
    const auto target = WorldFrameTarget::Current(input.width, input.height);
    WorldFrameSlot slot;
    const bool sealed = slot.Seal(published,
        {input.planes.color, input.width, input.height, std::size_t(surface.Stride())}, false, target);
    surface.Unlock();
    if (!sealed) {
        std::fprintf(stderr, "Actor seal declined: layers=%d mixed=%d stale=%d mapping=%d incomplete=%d\n",
            published.actors.CanDetach(target.world, published.publication.Version(),
                published.prefix.commands, published.render.worldEnd, published.hudStart,
                published.voxels.size(), published.projections.size()), batch.actorSources.mixed,
            !published.publication.Current(), published.outsideMapping, published.incomplete.Is_Valid());
        published.changes = saved;
        return false;
    }
    const bool moved = published.actors.Empty();
    const auto pinned = [&](const SpriteRasterInput& owned) {
        return owned.commands.data() == input.commands.data() && owned.planes.color != input.planes.color;
    };
    const int tick = Frame;
    HRESULT status = E_FAIL;
    if (offload && Workers::AllowedHelpers()) {
        ActorRasterJob<Render> job{render};
        auto& pool = Workers::SharedPool();
        const auto work = pool.Create(ActorRasterJob<Render>::Run, &job, 1);
        const bool detached = work && slot.Dispatch(slot.Ticket(),
            [&](const SpriteRasterInput& owned, const SceneColors888*) noexcept {
                if (!pinned(owned)) return false;
                job.input = owned;
                return true;
            });
        if (detached) {
            // Deliberately delay execution until AFTER invalidating the
            // source. No scheduling race can hide a borrowed native pose.
            ++Frame;
            advance();
            SubmitThreadpoolWork(work);
        }
        pool.Close(work);
        if (detached && slot.FinishDispatch(slot.Ticket(), job.ok)) {
            status = S_OK;
            std::puts("PASS sealed actor frame rasterized on a separate engine worker");
        }
    } else {
        if (offload) std::puts("SKIP worker on single-core host, checking synchronous replay");
        ++Frame;
        advance();
        status = slot.Consume(slot.Ticket(), target,
            [&](const SpriteRasterInput& owned, const SceneColors888*) {
                return pinned(owned) && render(owned) ? S_OK : E_FAIL;
            });
    }
    Frame = tick;
    const auto returned = slot.ReturnTo(published, slot.Ticket(), status);
    published.changes = saved;
    if (!moved || returned != WorldReturn::Confirmed || published.actors.Empty()) {
        std::fprintf(stderr, "Actor replay failed: moved=%d status=%08lx return=%d empty=%d\n",
            moved, static_cast<unsigned long>(status), int(returned), published.actors.Empty());
        return false;
    }
    return true;
}
} // namespace YR::Display
