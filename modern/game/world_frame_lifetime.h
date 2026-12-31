// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/world_lifetime.h"
#include <atomic>
#include <cstdint>

namespace YR::Display::SpriteDetail {
// A submission attempt number alone does not identify a publication. The
// producer can begin replacing it before assigning the next attempt number.
struct WorldTicket {
    std::uint64_t serial{}, revision{};
    explicit operator bool() const noexcept { return serial != 0; }
    bool operator==(const WorldTicket&) const = default;
};

class WorldPublication {
    static inline std::atomic<std::uint64_t> sequence{};
    const std::uint64_t owner = sequence.fetch_add(1, std::memory_order_relaxed) + 1;
    std::uint64_t lifetime = ECS::WorldLifetime();
    std::uint64_t version = 1;
    WorldTicket detached{};
public:
    WorldPublication() = default;
    WorldPublication(const WorldPublication&) = delete;
    WorldPublication& operator=(const WorldPublication&) = delete;
    bool Current() const noexcept { return lifetime == ECS::WorldLifetime(); }
    std::uint64_t Owner() const noexcept { return owner; }
    std::uint64_t Version() const noexcept { return version; }
    bool Detached() const noexcept { return bool(detached); }
    bool Holds(WorldTicket ticket) const noexcept { return ticket && detached == ticket && Current(); }

    // Before the first write, including a replacement that may later fail.
    void Replace() noexcept
    {
        detached = {};
        ++version;
        lifetime = ECS::WorldLifetime();
    }
    WorldTicket Take(std::uint64_t revision) noexcept
    {
        if (detached || !revision || !Current()) return {};
        auto id = sequence.fetch_add(1, std::memory_order_relaxed) + 1;
        if (!id) id = sequence.fetch_add(1, std::memory_order_relaxed) + 1;
        return detached = {id, revision};
    }
    bool Return(WorldTicket ticket, bool unchanged) noexcept
    {
        if (!ticket || detached != ticket) return false;
        detached = {};
        if (unchanged && Current()) return true;
        ++version;
        return false;
    }
};

// Window-owner state. Only the immutable ticket crosses a call boundary.
// No wait, device, surface, plugin callback or pointer into an active world.
enum class WorldReturn { Ignored, Superseded, Retry, Confirmed };
class WorldFlight {
    enum class Step { Free, Ready, Submitting, Submitted, Refused };
    Step step = Step::Free;
    WorldTicket ticket{};
    std::uint64_t owner{};
    bool revoked{};
public:
    WorldFlight() = default;
    WorldFlight(const WorldFlight&) = delete;
    WorldFlight& operator=(const WorldFlight&) = delete;
    bool Free() const noexcept { return step == Step::Free; }
    bool Revoked() const noexcept { return revoked; }
    WorldTicket Ticket() const noexcept { return ticket; }
    bool Owns(WorldTicket value) const noexcept { return value && ticket == value; }
    bool CanReturn(const WorldPublication& publication, WorldTicket value) const noexcept
    {
        return Owns(value) && publication.Owner() == owner && step != Step::Submitting;
    }
    bool Acquire(WorldPublication& publication, std::uint64_t revision) noexcept
    {
        if (!Free()) return false;
        ticket = publication.Take(revision);
        if (!ticket) return false;
        owner = publication.Owner();
        step = Step::Ready;
        return true;
    }
    void Revoke() noexcept { if (!Free()) revoked = true; }
    bool Begin(WorldTicket value, bool targetMatches) noexcept
    {
        if (!Owns(value) || revoked || step != Step::Ready) return false;
        step = targetMatches ? Step::Submitting : Step::Refused;
        return targetMatches;
    }
    // A refused handoff never ran a callback and never consumed a byte.
    // The owner can still use this same ticket for its synchronous fallback.
    void Decline(WorldTicket value) noexcept
    {
        if (Owns(value) && step == Step::Submitting) step = Step::Ready;
    }
    bool Finish(bool accepted) noexcept
    {
        if (step != Step::Submitting) return false;
        step = accepted ? Step::Submitted : Step::Refused;
        return true;
    }
    WorldReturn Release(WorldPublication& publication, WorldTicket value,
        bool unchanged, bool success) noexcept
    {
        if (!CanReturn(publication, value)) return WorldReturn::Ignored;
        const bool accepted = !revoked && step == Step::Submitted && success;
        step = Step::Free;
        ticket = {};
        owner = 0;
        revoked = false;
        if (!publication.Return(value, unchanged)) return WorldReturn::Superseded;
        return accepted ? WorldReturn::Confirmed : WorldReturn::Retry;
    }
};
} // namespace YR::Display::SpriteDetail
