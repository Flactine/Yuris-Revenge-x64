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
// A native callback may retire the view in the middle of a display walk.
// Invalidate the current item and every suspended caller on this thread.
// Workers still validate the atomic epoch at publication and consumption.
class WorldViewIteration {
    static inline thread_local WorldViewIteration* active{};
    WorldViewIteration* const outer = active;
public:
    bool valid{true}, live{};
    WorldViewIteration() noexcept { active = this; }
    ~WorldViewIteration() { active = outer; }
    WorldViewIteration(const WorldViewIteration&) = delete;
    void Abort() noexcept { valid = live = false; }
    static void Retire() noexcept
    {
        for (auto* it = active; it; it = it->outer) it->Abort();
    }
};

inline void RetireWorldViews() noexcept
{
    worldLifetime.fetch_add(1, std::memory_order_release);
    WorldViewIteration::Retire();
}
} // namespace YR::ECS
