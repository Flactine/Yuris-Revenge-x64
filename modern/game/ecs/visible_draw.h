// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_lifetime.h"
#include <cstdint>
#include <memory>
#include <new>

namespace YR::ECS {
// Display-thread publication only. Values are host-private, are never saved,
// and authorize neither visibility nor access to the live object.
struct VisibleDrawInput {
    std::uint64_t generation{}, registration{};
    int id{}, kind{};
    int x{}, y{}, z{}, centerX{}, centerY{}, centerZ{};
    int pixelX{}, pixelY{}, cameraX{}, cameraY{}, width{}, height{};
    unsigned layerRevision{};
    bool onBridge{};
    std::uint64_t registrations{}, lifetime{};
    int live{};

    // Reference() already validated the registration on publication. The
    // target index's monotone insertion sequence plus live count rules out
    // address or ID reuse without another search on either consumer.
    template<class Index> bool Identity(const Index& index, int currentID, int currentKind) const noexcept
    {
        return generation && registration && currentID == id && currentKind == kind &&
            registrations == index.RegistrationSequence() && live == index.Count() &&
            lifetime == WorldLifetime();
    }
    template<class Coord> bool Position(const Coord& p, bool bridge) const noexcept
    { return x == p.X && y == p.Y && z == p.Z && onBridge == bridge; }
    template<class Coord> bool Center(const Coord& p) const noexcept
    { return centerX == p.X && centerY == p.Y && centerZ == p.Z; }
    bool Camera(int cx, int cy, int w, int h, unsigned revision) const noexcept
    {
        return cameraX == cx && cameraY == cy && width == w && height == h &&
            layerRevision == revision;
    }
};

inline thread_local const VisibleDrawInput* visibleDrawInput{};
struct VisibleDrawScope {
    const VisibleDrawInput* previous = visibleDrawInput;
    explicit VisibleDrawScope(const VisibleDrawInput* input) noexcept { visibleDrawInput = input; }
    ~VisibleDrawScope() { visibleDrawInput = previous; }
};

// Fixed storage is constructed once per display thread, not cleared or
// allocated every frame. Its ordinal is the existing ForegroundSlots ordinal.
// The normal layer walk fills it; there is no second world/candidate scan.
template<int Capacity = 2048> class VisibleDrawFrame {
    struct Entry { VisibleDrawInput input; std::uint64_t publication{}; };
    Entry entries[Capacity]{};
    std::uint64_t publication{};
    std::uint64_t lifetime{};
    bool busy{};
public:
    bool Begin() noexcept
    {
        if (busy || publication == UINT64_MAX) return false;
        busy = true;
        lifetime = WorldLifetime();
        ++publication;
        return true;
    }
    void End() noexcept { busy = false; }
    template<class Index>
    const VisibleDrawInput* Publish(int ordinal, VisibleDrawInput input, const Index& index) noexcept
    {
        if (!busy || ordinal < 0 || ordinal >= Capacity || !input.registration ||
            !input.generation || lifetime != WorldLifetime()) return nullptr;
        input.lifetime = lifetime;
        input.registrations = index.RegistrationSequence();
        input.live = index.Count();
        entries[ordinal] = {input, publication};
        return &entries[ordinal].input;
    }
    const VisibleDrawInput* Get(int ordinal) const noexcept
    {
        return busy && ordinal >= 0 && ordinal < Capacity && lifetime == WorldLifetime() &&
            entries[ordinal].publication == publication ? &entries[ordinal].input : nullptr;
    }
};
struct VisibleDrawFrameScope {
    VisibleDrawFrame<>* active{};
    VisibleDrawScope reset{nullptr};
    explicit VisibleDrawFrameScope(bool enabled) noexcept
    {
        if (!enabled) return;
        // Avoid reserving the large foreground table in every OS thread's
        // TLS block. Only the drawing owner constructs one on first use.
        static thread_local std::unique_ptr<VisibleDrawFrame<>> frame(new (std::nothrow) VisibleDrawFrame<>);
        if (frame && frame->Begin()) active = frame.get();
    }
    ~VisibleDrawFrameScope() { if (active) active->End(); }
    VisibleDrawFrameScope(const VisibleDrawFrameScope&) = delete;
};
}
