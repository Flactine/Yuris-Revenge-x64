// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "actor_layers.h"
#include <cstdint>
#include <memory>
#include <new>

namespace YR::ECS {
// A projection value cached inside one native draw scope. These numbers are
// not a Common entity reference and authorize neither visibility nor access
// to a live object. No object pointer or per-object registration is retained.
struct VisibleDrawInput {
    int id{}, kind{};
    int x{}, y{}, z{}, centerX{}, centerY{}, centerZ{};
    int pixelX{}, pixelY{}, cameraX{}, cameraY{}, width{}, height{};
    unsigned layerRevision{};
    bool onBridge{}, centerRejected{};
    std::uint64_t registrationSequence{};
    BattleView viewer{};
    int live{};

    // The native layer already supplies the current object to each caller.
    // Reuse only its pure projection: matching ID/kind, current coordinates
    // and camera cannot expose another object's data. Sequence plus live
    // count conservatively rejects registration changes between consumers,
    // without resolving or granting validity to an entity handle.
    template<class Index> bool Identity(const Index& index, int currentID, int currentKind) const noexcept
    {
        return id > 0 && currentID == id && currentKind == kind &&
            registrationSequence == index.RegistrationSequence() && live == index.Count() &&
            viewer.world == WorldLifetime();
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

// The owner already projected the center before publishing. Keep one
// independently keyed, lazy render origin beside that immutable input.
// Only the drawing thread fills this slot. Never store clip-relative pixels.
struct VisibleDrawRecord : VisibleDrawInput {
    struct Origin {
        int x{}, y{}, z{}, pixelX{}, pixelY{};
        bool ready{}, accepted{};
    } render;
    // Only registered actors opt into the body-to-foreground handoff.
    // The projection above remains usable without an actor identity.
    ActorIdentity actor{};

    template<class Index, class Coord>
    bool Matches(const Index& index, int currentID, int currentKind, const Coord& position,
        bool bridge, BattleView key, int cx, int cy, int w, int h, unsigned revision) const noexcept
    {
        return viewer == key && Position(position, bridge) && Camera(cx, cy, w, h, revision) &&
            Identity(index, currentID, currentKind);
    }

    // The caller validates the owner first and still supplies the live
    // requested coordinate. A changed attachment cannot inherit old pixels.
    template<class Coord, class Point, class Project>
    bool ProjectAnchor(const Coord& coord, Point& pixel, Project&& project)
    {
        if (Center(coord)) {
            pixel.X = pixelX;
            pixel.Y = pixelY;
            // A large foundation may be accepted by the world rectangle
            // with its center outside the projection margin.
            return !centerRejected;
        }
        if (render.ready && render.x == coord.X && render.y == coord.Y && render.z == coord.Z) {
            pixel.X = render.pixelX;
            pixel.Y = render.pixelY;
            return render.accepted;
        }
        // Native projection writes a point even on rejection. Building
        // extras and bomb icons use it; other callers test the return value.
        const bool accepted = project(coord, pixel);
        render = {coord.X, coord.Y, coord.Z, pixel.X, pixel.Y, true, accepted};
        return accepted;
    }
};

inline thread_local VisibleDrawRecord* visibleDrawInput{};
struct VisibleDrawScope {
    VisibleDrawRecord* previous = visibleDrawInput;
    explicit VisibleDrawScope(VisibleDrawRecord* input) noexcept { visibleDrawInput = input; }
    ~VisibleDrawScope() { visibleDrawInput = previous; }
    VisibleDrawScope(const VisibleDrawScope&) = delete;
};

// Fixed storage is constructed once per display thread, not cleared or
// allocated every frame. Its ordinal is the existing ForegroundSlots ordinal.
// The normal layer walk fills it; there is no second world/candidate scan.
template<int Capacity = 2048> class VisibleDrawFrame {
    struct Entry { VisibleDrawRecord input; std::uint64_t publication{}; };
    Entry entries[Capacity]{};
    std::uint64_t publication{};
    BattleView viewer{};
    bool busy{};
public:
    bool Begin(BattleView key) noexcept
    {
        if (busy || publication == UINT64_MAX || key.world != WorldLifetime()) return false;
        busy = true;
        viewer = key;
        ++publication;
        return true;
    }
    void End() noexcept { busy = false; }
    template<class Index>
    VisibleDrawRecord* Publish(int ordinal, VisibleDrawInput input, const Index& index, BattleView key) noexcept
    {
        if (!busy || ordinal < 0 || ordinal >= Capacity || input.id <= 0 ||
            viewer != key || key.world != WorldLifetime()) return nullptr;
        input.viewer = key;
        input.registrationSequence = index.RegistrationSequence();
        input.live = index.Count();
        entries[ordinal] = {{input, {}}, publication};
        return &entries[ordinal].input;
    }
    VisibleDrawRecord* Get(int ordinal, BattleView key) noexcept
    {
        return busy && ordinal >= 0 && ordinal < Capacity && viewer == key && key.world == WorldLifetime() &&
            entries[ordinal].publication == publication ? &entries[ordinal].input : nullptr;
    }
};
struct VisibleDrawFrameScope {
    VisibleDrawFrame<>* active{};
    VisibleDrawScope reset{nullptr};
    VisibleDrawFrameScope(bool enabled, BattleView key) noexcept
    {
        if (!enabled) return;
        // Avoid reserving the large foreground table in every OS thread's
        // TLS block. Only the drawing owner constructs one on first use.
        static thread_local std::unique_ptr<VisibleDrawFrame<>> frame(new (std::nothrow) VisibleDrawFrame<>);
        if (frame && frame->Begin(key)) active = frame.get();
    }
    ~VisibleDrawFrameScope() { if (active) active->End(); }
    VisibleDrawFrameScope(const VisibleDrawFrameScope&) = delete;
};
}
