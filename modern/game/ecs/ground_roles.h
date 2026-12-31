// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "layer_mask.h"
#include "world_lifetime.h"
#include <memory>
#include <new>

namespace YR::ECS {

// Ground sort order is shared by the static and moving passes. Only an
// object's immutable class is relevant here. A new slot may be either role
// until an existing walk visits it. No camera, owner, fog or animation state.
class GroundRoles {
    LayerMask notBuilding, notTerrain;
    std::uint64_t world{};
    int size{};
public:
    static constexpr int Minimum = LayerMask::Bits;
    bool Active() const noexcept { return size != 0; }
    bool Matches(int count) const noexcept { return count == size && Active(); }
    void Reset() noexcept { size = 0; }

    bool Begin(int count) noexcept
    {
        if (count < Minimum || count > LayerMask::Capacity) {
            Reset();
            return false;
        }
        const auto next = WorldLifetime();
        if (world != next || size != count) {
            world = next;
            size = count;
            notBuilding.Clear(count);
            notTerrain.Clear(count);
        }
        return true;
    }

    void Observe(int i, bool building, bool terrain) noexcept
    {
        if (unsigned(i) >= unsigned(size)) return;
        if (!building) notBuilding.Exclude(i);
        if (!terrain) notTerrain.Exclude(i);
    }

    // Both passes retain their original, opposite traversal directions.
    int Building(int i) const noexcept { return notBuilding.Next(i, size); }
    int Terrain(int i) const noexcept { return notTerrain.Previous(i, size); }

    void Insert(int i, int oldCount) noexcept
    {
        if (!size) return;
        if (oldCount != size || size == LayerMask::Capacity || i < 0 || i > size) return Reset();
        notBuilding.Insert(i, size);
        notTerrain.Insert(i, size);
        ++size;
    }
    void Erase(int i, int oldCount) noexcept
    {
        if (!size) return;
        if (oldCount != size || i < 0 || i >= size) return Reset();
        notBuilding.Erase(i, size);
        notTerrain.Erase(i, size);
        --size;
    }
    void SwapAdjacent(int i) noexcept
    {
        if (i < 0 || i >= size - 1) return Reset();
        notBuilding.SwapAdjacent(i);
        notTerrain.SwapAdjacent(i);
    }
};

// No space in native or serialized objects. Do not allocate while mutating a
// layer or inside a job. An unavailable index leaves native visits unchanged.
inline thread_local std::unique_ptr<GroundRoles> groundRoles;

inline GroundRoles* OpenGroundRoles(int count) noexcept
{
    if (!groundRoles && count >= GroundRoles::Minimum && count <= LayerMask::Capacity)
        groundRoles.reset(new(std::nothrow) GroundRoles);
    return groundRoles && groundRoles->Begin(count) ? groundRoles.get() : nullptr;
}

inline void ClearGroundRoles() noexcept
{
    if (groundRoles) groundRoles->Reset();
}
} // namespace YR::ECS
