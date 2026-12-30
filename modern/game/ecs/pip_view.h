// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include <climits>
#include <memory>
#include <type_traits>

namespace YR::ECS {
struct PipPoint { int x, y; };
enum class PipArt : unsigned char { Primary, Secondary };
enum class PipOrder : unsigned char { Garrison, Absorbed, Cargo };

// Capture one frame number per occupied slot. Empty seats are implicit.
// Only unusually large occupied loads need a spill buffer. No linked game
// objects or uninitialized slots are exposed to the consumer.
class PipSlots {
    static constexpr int LocalCount = 32;
    int local[LocalCount];
    std::unique_ptr<int[]> extra;
    int capacity, used{};
    PipOrder order;

    void Push(int frame)
    {
        if (used < LocalCount) local[used] = frame;
        else {
            if (!extra) extra.reset(new int[capacity - LocalCount]);
            extra[used - LocalCount] = frame;
        }
        ++used;
    }
public:
    PipSlots(int size, PipOrder mode) noexcept : capacity(size), order(mode) {}
    int Size() const noexcept { return capacity; }
    bool Full() const noexcept { return used >= capacity; }
    void Add(int frame, int slots = 1)
    {
        if (Full()) return;
        // Cargo arrives newest first. In reverse display order the extra
        // size markers follow their passenger, even at truncated capacity.
        if (order == PipOrder::Cargo)
            for (int i = 1; i < slots && used + 1 < capacity; ++i) Push(3);
        Push(frame);
    }
    int FrameAt(int column) const noexcept
    {
        if (column >= used) return order == PipOrder::Garrison ? 6 : 0;
        const int i = order == PipOrder::Cargo ? used - column - 1 : column;
        return i < LocalCount ? local[i] : extra[i - LocalCount];
    }
};

// One native overlay. Rules, visibility and callbacks stay with the owner.
// Each group can be submitted independently on either side of a replacement
// callback. Position and frame expansion never need an actor or an SHP.
class PipView {
    BattleView view;
    std::int64_t x0, y0;
    PipPoint step, nativeStep;
    PipArt art;

    template<class Paint>
    void Emit(Paint& paint, PipArt slot, int frame, PipPoint stride, std::int64_t i, int dy = 0, bool flash = false) const
    {
        const auto x = x0 + i * stride.x, y = y0 + i * stride.y + dy;
        if (x >= INT_MIN && x <= INT_MAX && y >= INT_MIN && y <= INT_MAX)
            paint(slot, frame, int(x), int(y), flash);
    }
public:
    PipView(BattleView key, PipPoint point, bool building, bool infantry, PipPoint generic, bool ammo) noexcept
        : view(key), x0(std::int64_t(point.x) + (building || infantry ? 6 : -5)),
          y0(std::int64_t(point.y) - int(building)),
          step(generic), nativeStep{4, building ? 2 : 0}, art(building ? PipArt::Primary : PipArt::Secondary)
    {
        if (ammo) step = nativeStep;
    }
    template<class Paint>
    void Spawns(BattleView current, int size, int docked, PipPoint stride, Paint&& paint) const
    {
        if (current != view) return;
        for (int i = 0; i < size; ++i) Emit(paint, art, i < docked, stride, i);
    }
    template<class Paint>
    void Seats(BattleView current, const PipSlots& slots, bool gunner, Paint&& paint) const
    {
        if (current != view) return;
        for (int i = 0; i < slots.Size(); ++i)
            Emit(paint, art, slots.FrameAt(i), step, std::int64_t(i) + (gunner && i ? 2 : 0));
    }
    template<class Paint>
    void Charge(BattleView current, int size, int filled, bool overloaded, bool flash, Paint&& paint) const
    {
        if (current != view) return;
        int i = 0;
        for (; i < size; ++i) Emit(paint, art, i < filled, step, i);
        if (overloaded) Emit(paint, art, flash ? 3 : 4, step, i);
    }
    template<class Paint>
    void Minerals(BattleView current, int size, int capacity, float ore, float gems, float gold,
        float other, Paint&& paint) const
    {
        if (current != view || capacity <= 0) return;
        // Preserve the float sum before the two independently rounded ratios.
        int green = int(size * (double(ore + gems + gold) / capacity) + 0.5);
        int blue = int(size * (double(other) / capacity) + 0.5);
        for (int i = 0; i < size; ++i) {
            int frame = 0;
            if (blue > 0) { frame = 5; --blue; }
            else if (green > 0) { frame = 2; --green; }
            Emit(paint, art, frame, step, i);
        }
    }
    template<class Paint>
    void Ammunition(BattleView current, int size, int count, int ammo, int wrap, Paint&& paint) const
    {
        if (current != view || wrap < 0) return;
        if (!wrap) {
            for (int i = 0; i < size && i < count; ++i)
                Emit(paint, PipArt::Secondary, 13, nativeStep, i, -3);
            return;
        }
        // The original searches full capacity rows from top to bottom per
        // column. A partial capacity row never contributes to the frame.
        const int rows = size > 0 ? size / wrap : 0;
        const int available = ammo > 0 ? ammo : 0;
        const int full = available / wrap;
        const int remainder = available % wrap;
        for (int i = 0; i < wrap; ++i) {
            const int layers = full >= rows ? rows : full + (i < remainder);
            if (layers <= INT_MAX - 14)
                Emit(paint, PipArt::Secondary, 14 + layers, nativeStep, i, -3);
        }
    }
    template<class Paint>
    void Healing(BattleView current, int frame, PipPoint offset, bool flash, Paint&& paint) const
    {
        if (current != view) return;
        Emit(paint, PipArt::Primary, frame, offset, 1, 0, flash);
    }
};
static_assert(std::is_trivially_copyable_v<PipView>);
} // namespace YR::ECS
