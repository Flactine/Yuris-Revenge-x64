// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "layer_mask.h"
#include "world_lifetime.h"
#include <cstdint>
#include <memory>
#include <new>

namespace YR::ECS {
// Positions in FoggedObjectIndex can all change when its next lookup
// sorts an insertion, including several snapshots with the same key.
// Never use pointer identity or an unchanged count as proof of stability.
inline thread_local std::uint64_t fogOrder = 1;
inline void FogRecordsChanged() noexcept { ++fogOrder; }

// A frozen image's world bounds include its attachments. During a normal
// repaint remember only which slots cannot intersect a nearby camera.
// The actual clip, CanDraw, cell fog and art are still evaluated live.
class FrozenFogView {
    static constexpr int Margin = 128;
    struct Area {
        std::int64_t left, top, right, bottom;
        bool Covers(Area other) const noexcept
        {
            return left <= other.left && top <= other.top &&
                right >= other.right && bottom >= other.bottom;
        }
    };
    LayerMask outside;
    Area area{};
    std::uint64_t world{}, order{};
    int size{};
    bool busy{};

public:
    class Pass {
        WorldViewIteration walk;
        FrozenFogView* owner{};
        const std::uint64_t start = fogOrder;
        const int total, limit;
        bool reuse{};

    public:
        Pass(FrozenFogView* view, int count, int x, int y, int width, int height) noexcept
            : total(count), limit(count < LayerMask::Capacity ? count : LayerMask::Capacity)
        {
            if (!view || view->busy || count < LayerMask::Bits || width <= 0 || height <= 0) return;
            owner = view;
            view->busy = true;
            const Area window{x, y, std::int64_t(x) + width, std::int64_t(y) + height};
            const auto world = WorldLifetime();
            if (view->world == world && view->order == start && view->size == count &&
                view->area.Covers(window)) {
                reuse = true;
                return;
            }
            view->size = 0;
            view->world = world;
            view->order = start;
            view->area = {window.left - Margin, window.top - Margin, window.right + Margin, window.bottom + Margin};
            // Clear only the live words. A missing observation always means
            // "visit", never an assumption about the snapshot's visibility.
            view->outside.Clear(limit);
        }
        ~Pass() { if (owner) owner->busy = false; }
        bool Current() const noexcept { return walk.valid && start == fogOrder; }
        bool Reusing() const noexcept { return reuse; }

        int Next(int first) const noexcept
        {
            if (!Current()) return total;
            // The uncached tail, if any, follows the original ordered walk.
            return reuse ? owner->outside.Next(first, limit) : first;
        }

        void Observe(int slot, int x, int y, int width, int height) noexcept
        {
            if (!owner || reuse || unsigned(slot) >= unsigned(limit) || width <= 0 || height <= 0) return;
            const auto& area = owner->area;
            if (x > area.right || y > area.bottom || std::int64_t(x) + width < area.left ||
                std::int64_t(y) + height < area.top) owner->outside.Exclude(slot);
        }

        void Complete() noexcept
        {
            if (owner && !reuse && Current() && owner->world == WorldLifetime()) owner->size = total;
        }
    };
};

inline thread_local std::unique_ptr<FrozenFogView> frozenFog;
inline FrozenFogView* OpenFrozenFog(int count) noexcept
{
    if (count < LayerMask::Bits) return nullptr;
    if (!frozenFog) frozenFog.reset(new (std::nothrow) FrozenFogView);
    return frozenFog.get();
}
} // namespace YR::ECS
