// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <cstdint>

namespace YR::ECS {
// Presentation invalidation only. A scenario need not have a rendering
// extension installed. Its native generation and all serialized state stay
// untouched. A rejected load which never retired the world does not advance it.
inline std::atomic<std::uint64_t> worldLifetime{1};
inline std::uint64_t WorldLifetime() noexcept
{
    return worldLifetime.load(std::memory_order_acquire);
}
inline void RetireWorldViews() noexcept
{
    worldLifetime.fetch_add(1, std::memory_order_release);
}
} // namespace YR::ECS
