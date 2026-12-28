// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "building_shadow.h"
#include "render_preparation.h"
#include "forward_preparation.h"
#include <memory>
#include <new>

namespace YR::Display {

// No SHP handles or simulation pointers. Shape runs and the optional atlas
// survive eviction, map changes and a worker finishing after the owner.
using ShadowShape = std::shared_ptr<const BuildingSilhouette>;
using ShadowAtlas = std::shared_ptr<const std::vector<unsigned char>>;
struct BuildingCast {
    BuildingDepth depth;
    int minutes{}, frame{}, buildupFrames{-1};

    bool Project(BuildingProjection& out, const BuildingSilhouette& shape,
                 std::span<const BuildingPart> parts) const
    {
        if (buildupFrames >= 0)
            return out.ProjectBuildup(shape, minutes, depth, frame, buildupFrames);
        return out.Project(shape, minutes, parts, depth) || out.Project(shape, minutes);
    }
};

struct BuildingTask {
    using Result = BuildingProjection;
    static constexpr unsigned MaxParts = 23;
    BuildingCast cast;
    ShadowAtlas atlas;
    ShadowShape body;
    std::array<BuildingPart, MaxParts> parts;
    std::array<ShadowShape, MaxParts> held;
    unsigned count{};

    void Set(BuildingCast source, const ShadowAtlas& depths, const ShadowShape& base,
             std::span<const BuildingPart> pieces, const ShadowShape* owners) noexcept
    {
        cast = source;
        if (source.depth.pixels) atlas = depths;
        body = base;
        count = unsigned(pieces.size());
        for (unsigned i = 0; i < count; ++i) {
            held[i] = owners[i];
            parts[i] = {held[i].get(), pieces[i].x, pieces[i].y};
        }
    }

    bool Compute(Result& result) const noexcept
    {
        try { return cast.Project(result, *body, {parts.data(), count}); }
        catch (const std::bad_alloc&) { return false; }
    }

    void Reset() noexcept
    {
        atlas.reset();
        body.reset();
        for (unsigned i = 0; i < count; ++i) held[i].reset();
        count = 0;
    }
};

constexpr unsigned BuildingTaskLimit = 32;
inline PreparationBatch<BuildingTask, BuildingTaskLimit>& BuildingPreparation()
{
    static PreparationBatch<BuildingTask, BuildingTaskLimit> shared;
    return shared;
}

inline ForwardPreparation<BuildingTask>& BuildingForwardPreparation()
{
    static ForwardPreparation<BuildingTask> shared;
    return shared;
}

} // namespace YR::Display
