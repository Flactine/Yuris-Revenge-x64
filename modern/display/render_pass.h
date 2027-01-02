// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../game/extensions/render_api.h"
#include "../game/ecs/world_lifetime.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace YR::Display {

constexpr unsigned RenderInputMask = YR_RENDER_TILE_GEOMETRY | YR_RENDER_BUILDING_HEIGHT | YR_RENDER_LOCAL_LIGHT |
    YR_RENDER_SURFACES | YR_RENDER_SHADOWED_LIGHT;

// One atomic snapshot. A failed presenter replacement must not invalidate
// the last good device, nor can an old State retire its successor.
class RenderDevicePublication {
    inline static std::atomic<std::uint64_t> next{}, current{};
    std::uint64_t token{};
public:
    RenderDevicePublication() = default;
    RenderDevicePublication(const RenderDevicePublication&) = delete;
    RenderDevicePublication& operator=(const RenderDevicePublication&) = delete;
    ~RenderDevicePublication() { Revoke(); }
    void Revoke() noexcept
    {
        auto expected = token;
        token = 0;
        if (expected) current.compare_exchange_strong(expected, 0);
    }
    void Publish(bool compute, bool warp) noexcept
    {
        token = ((next.fetch_add(1, std::memory_order_relaxed) + 1u) << 8) | YR_RENDER_DX11 |
            (compute ? (YR_RENDER_VISIBLE_WORLD | RenderInputMask) : 0) | (warp ? YR_RENDER_WARP : 0);
        current.store(token, std::memory_order_release);
    }
    static YR_RenderDeviceInfoV1 Read() noexcept
    {
        const auto value = current.load(std::memory_order_acquire);
        return {sizeof(YR_RenderDeviceInfoV1), std::uint32_t(value & 255), value >> 8};
    }
    std::uint64_t Generation() const noexcept { return token >> 8; }
};

// Published by the game thread only. Clearing revokes retained and queued
// extension output without reading simulation state on the present thread.
inline std::atomic<std::uint64_t> renderScenario{};

// Only host memory crosses the publication mutex. The immediate context
// never obtains an extension callback, borrowed DXBC pointer or user data.
struct RenderProgram {
    std::vector<unsigned char> dxbc, impactDxbc;
    // The game thread schedules sound only after a successful Present.
    // Raster completion alone may be cancelled. No game pointer crosses threads.
    std::atomic<std::uint64_t> submittedFlash{};
    std::uint64_t handle{};
    unsigned inputs{}, cacheSlot{}; // Independent of transient per-frame draw order.
    std::uint32_t margins{}; // YR_RenderMargins, zero outside regional replay.
    bool pixelLocal{}; // Immutable, never folded into the GPU input mask.
    std::atomic<bool> active{true};
    std::atomic<std::uint32_t> status{YR_RENDER_PENDING};
};

struct ImpactBatch {
    std::array<YR_ImpactV1,YR_MAX_IMPACTS> events{};
};
static_assert(sizeof(YR_ImpactV1)==32 && sizeof(ImpactBatch)==4096);

struct RenderDispatch {
    std::shared_ptr<RenderProgram> program;
    YR_RenderParametersV1 parameters;
    // A live edit changes only future submissions. Never mutate the shared
    // program while the presenter may still be reading an earlier frame.
    unsigned inputs = ~0u;
    std::uint64_t flash{};
    std::shared_ptr<const ImpactBatch> impacts{};
    unsigned impactCount{};
    unsigned Inputs() const noexcept { return inputs == ~0u ? program->inputs : inputs; }
};

struct RenderSubmission {
    YR_RenderFrameV1 frame{};
    std::array<RenderDispatch, YR_RENDER_MAX_PASSES> passes;
    unsigned count{}, worldEnd{};
    // Host only. Replay seeks can retire views without changing the scenario.
    std::uint64_t world{};

    void Clear() noexcept
    {
        while (count) passes[--count] = {};
        worldEnd = 0;
        world = 0;
    }
};

// Null even in standalone raster/queue builds. Installed on the game thread
// only while at least one extension actually subscribes to this stage.
inline thread_local unsigned requestedRenderInputs{};
inline thread_local void (*prepareWorldPasses)(RenderSubmission&) noexcept = nullptr;

// Shared binary layout with render_pass.inc, including the cbuffer rows.
static_assert(sizeof(YR_RenderFrameV1) == 96 && offsetof(YR_RenderFrameV1, device) == 16 &&
    offsetof(YR_RenderFrameV1, width) == 32 && offsetof(YR_RenderFrameV1, right) == 48 &&
    offsetof(YR_RenderFrameV1, screen_width) == 64 && offsetof(YR_RenderFrameV1, sun_ray_x) == 80);
static_assert(sizeof(YR_RenderParametersV1) == 128);
} // namespace YR::Display
