// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"

#include <cstddef>
#include <limits>
#include <type_traits>

namespace YR::ECS {

// The simulation owns the entity. The renderer owns the submitted values.
// A source is valid for one draw only; a detached frame may still present
// after the simulation tick has advanced, never after a view retirement.
struct ActorFrame {
    BattleView view{};
    std::uint64_t generation{};
    int tick{}, cameraX{}, cameraY{}, width{}, height{};
    bool operator==(const ActorFrame&) const noexcept = default;
};

// Supplement an accepted native slot, which already carries id and kind.
// An empty registration means the normal native path, not a new identity.
struct ActorIdentity {
    std::uint64_t generation{}, registration{};
    int tick{}, owner{-1};

    bool Matches(std::uint64_t scenario, std::uint64_t serial, int frame, int house) const noexcept
    {
        return registration && generation == scenario && registration == serial &&
            tick == frame && owner == house;
    }

    template<class Index, class Subject>
    bool Registered(const Index& index, int id, const Subject* expected,
        std::uint64_t sequence, int count) const noexcept
    {
        if (!registration || !expected || id <= 0) return false;
        // An unchanged serial and count prove no removal since capture.
        // The ordinal may have changed independently; check it at the owner.
        if (sequence == index.RegistrationSequence() && count == index.Count()) return true;
        const auto* entry = index.Find_Index(id);
        return entry && entry->Registration == registration && entry->Data == expected;
    }
};

enum class ActorPass : unsigned char {
    None, Underlay, Payload, Shadow, Body, Status, Animation, Particle, Projectile, Debris, Wave,
    PostEffect, BattleCanvas
};

// World lighting closes before object status, native beam effects and the
// extension canvas. These passes may interleave without re-opening the world.
constexpr bool AfterWorld(ActorPass pass) noexcept
{
    return pass == ActorPass::Status || pass == ActorPass::PostEffect || pass == ActorPass::BattleCanvas;
}

// Producer-only binding. Borrow the same frame for nested passes, even
// when a payload returns early. Queue copies its values before returning.
// Neither the binding nor its address ever enters a raster command.
struct ActorDraw {
    const ActorFrame* source;
    ActorPass pass;
    // Owner-thread token. Copies only into the producer scratch slot.
    std::uint16_t motion{};
};
inline thread_local const ActorDraw* activeActorDraw{};

// A sling can enter either native aircraft or vehicle drawing. Its body
// remains part of the carrier payload, even after a nested shadow scope.
inline ActorPass BodyPass() noexcept
{
    return activeActorDraw && activeActorDraw->pass == ActorPass::Payload
        ? ActorPass::Payload : ActorPass::Body;
}
class ActorPassScope {
    const ActorDraw* previous = activeActorDraw;
    ActorDraw current;
public:
    ActorPassScope(const ActorFrame* source, ActorPass pass) noexcept
        : current{source, pass}
    {
        if (previous && previous->source == source) current.motion = previous->motion;
        activeActorDraw = source ? &current : nullptr;
    }
    explicit ActorPassScope(ActorPass pass) noexcept
        : ActorPassScope(activeActorDraw ? activeActorDraw->source : nullptr, pass) {}
    void Set(ActorPass pass) noexcept { current.pass = pass; }
    ActorPassScope(const ActorPassScope&) = delete;
    ~ActorPassScope() { activeActorDraw = previous; }
};

// Pending commands can be compacted for immediate CPU reads. Keep the
// pass ON the draw, not its old array index. Bind offsets only for commands
// actually placed, after any terrain prefix, voxel binding and world lights.
struct ActorSources {
    ActorFrame frame{};
    bool mixed{};
    void Include(const ActorFrame& source) noexcept
    {
        if (!source.generation || !source.view.world) mixed = true;
        else if (!frame.generation) frame = source;
        else if (frame != source) mixed = true;
    }
};

class ActorLayers {
    static constexpr std::size_t Absent = (std::numeric_limits<std::size_t>::max)();
    std::size_t first = Absent, worldLimit{}, foregroundBegin = Absent, limit{}, projectionLimit{};
    std::uint64_t world{}, version{};
    unsigned passes{};
    bool invalid{};
public:
    bool Empty() const noexcept { return !passes; }
    bool Has(ActorPass pass) const noexcept { return (passes & (1u << unsigned(pass))) != 0; }

    void Append(ActorPass pass, std::size_t begin, std::size_t end, std::size_t projections) noexcept
    {
        if (pass == ActorPass::None) return;
        // The final stream is append-only. A later command must never hide
        // an earlier invalid range or re-open a sealed publication.
        if (version || end <= begin || begin < limit || projections < projectionLimit ||
            (foregroundBegin != Absent && !AfterWorld(pass))) invalid = true;
        if (first == Absent) first = begin;
        if (AfterWorld(pass)) {
            if (foregroundBegin == Absent) foregroundBegin = begin;
        } else worldLimit = end;
        limit = end;
        projectionLimit = projections;
        passes |= 1u << unsigned(pass);
    }

    // GPU execution needs no IDs or camera lookups. The owning scene
    // supplies finalized commands, their atlas owners and the exact camera.
    void Bind(const ActorSources& sources, std::uint64_t revision) noexcept
    {
        if (Empty()) return;
        if (version || !revision || sources.mixed || !sources.frame.generation) invalid = true;
        world = sources.frame.view.world;
        version = revision;
    }

    bool CanDetach(std::uint64_t lifetime, std::uint64_t revision, std::size_t terrain,
        std::size_t worldEnd, std::size_t hudStart, std::size_t owners, std::size_t projections) const noexcept
    {
        return Empty() || (!invalid && world && world == lifetime && version == revision && terrain <= first &&
            first < limit && worldLimit <= worldEnd && worldEnd <= foregroundBegin &&
            worldEnd <= hudStart && limit <= hudStart &&
            projectionLimit <= projections && projections == owners);
    }
};
static_assert(std::is_trivially_copyable_v<ActorFrame> && std::is_trivially_copyable_v<ActorIdentity> &&
    std::is_trivially_copyable_v<ActorLayers>);
} // namespace YR::ECS
