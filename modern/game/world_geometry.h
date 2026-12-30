// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_frame_lifetime.h"
#include "../display/raster_preparation.h"

namespace YR::Display::SpriteDetail {

// Window-thread admission, independent of both the draw-buffer loan and the
// eventual GPU submission attempt. The worker receives only a compact copy
// of command coverage. A new publication, surface access, or a software
// retry never has to wait for it or recover a borrowed vector from it.
class WorldGeometry final {
    RasterBins::PreparationSlot& slot;
    RasterBins::Preparation job;
    std::uint64_t next{}, ticket{}, world{}, owner{}, version{}, device{}, previous{};
public:
    explicit WorldGeometry(RasterBins::PreparationSlot& storage = RasterBins::SharedPreparation()) noexcept
        : slot(storage) {}

    std::uint64_t Ticket() const noexcept { return ticket; }
    bool Current() const noexcept { return ticket && world == ECS::WorldLifetime(); }
    bool Current(std::uint64_t generation) const noexcept { return Current() && device == generation; }

    // A rejected second request must leave the first one intact. A busy
    // worker, over-budget layout or allocation failure uses the normal draw.
    bool Begin(const WorldPublication& source, std::uint64_t generation, std::uint64_t predecessor,
        unsigned width, unsigned height, std::span<const SpriteRasterCommand> commands) noexcept
    {
        if (ticket || !generation || !source.Current() || source.Detached() ||
            !job.Start(slot, width, height, commands)) return false;
        world = ECS::WorldLifetime();
        owner = source.Owner();
        version = source.Version();
        device = generation;
        previous = predecessor;
        if (!++next) ++next;
        ticket = next;
        return true;
    }

    void Cancel(std::uint64_t expected) noexcept
    {
        if (expected && expected == ticket) {
            job.Discard();
            ticket = 0;
        }
    }

    // Only once, at the final seal after HUD attachment. Matching revision
    // numbers alone cannot distinguish a replacement owner or a changed
    // incremental base. The raster validates each footprint in its existing
    // ordered input check, including same-count edits made after Begin().
    bool Transfer(RasterBins::Preparation& destination, const WorldPublication& source,
        std::uint64_t generation, std::uint64_t predecessor, unsigned width,
        unsigned height, std::size_t count) noexcept
    {
        if (!ticket) return false;
        const bool ok = Current() && source.Current() && source.Owner() == owner &&
            source.Version() == version && generation == device && previous == predecessor &&
            job.Matches(width, height, count) && destination.Take(job);
        if (!ok) job.Discard();
        ticket = 0;
        return ok;
    }
};
} // namespace YR::Display::SpriteDetail
