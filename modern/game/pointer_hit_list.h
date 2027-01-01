// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_capture.h"
#include "ecs/pointer_view.h"
#include "ecs/plan_hits.h"
#include "object.h"
#include "tactical.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <new>
#include <vector>

namespace YR::Display {
// Game thread only. A pending image consists of a small native prefix plus
// high-water overflow. Neither the worker nor DXGI sees any of these loans.
template<class Audience>
struct PointerHitList {
    using Hit = Tactical::Selectable;
    static constexpr int capacity = Tactical::MAX_SELECTABLE_OBJECTS;
    Hit* base;
    std::vector<Hit> overflow;
    ECS::PointerBands bands;
    ECS::PointerIdentities ids;
    ECS::PlanHits plans;
    Audience audience{};
    BattleCapture::Stamp image{};
    int x{}, y{};
    bool full{};

    explicit PointerHitList(Hit* storage) noexcept : base(storage) {}
    void Reset(Audience next, BattleCapture::Stamp stamp = {}, int ox = 0, int oy = 0) noexcept
    {
        plans.Reset();
        audience = next;
        image = stamp;
        x = ox;
        y = oy;
        full = false;
    }
    Hit& At(int index) noexcept { return index < capacity ? base[index] : overflow[index-capacity]; }
    bool Grow(int index) noexcept
    {
        if (index == INT_MAX) {
            full = true;
            return false;
        }
        const int next = index > INT_MAX / 2 ? INT_MAX : (std::max)(index * 2, 1024);
        try {
            overflow.resize(next - capacity);
        } catch (const std::bad_alloc&) {
            full = true;
            return false;
        }
        return true;
    }
    bool Add(int& count, ObjectClass* object, Point2D pos) noexcept
    {
        if (full || (count >= capacity + int(overflow.size()) && !Grow(count))) return false;
        ids.Add(count, reinterpret_cast<std::uintptr_t>(object));
        bands.Add(count, pos.X, pos.Y);
        At(count++) = {object, pos};
        return true;
    }
    void Detach(const AbstractClass* target, int count) noexcept
    {
        constexpr int step = ECS::PointerBands::stride;
        const auto bit = ids.Bit(reinterpret_cast<std::uintptr_t>(target));
        for (int first = 0; first < count; ) {
            const int end = first + (std::min)(count - first, step);
            if (ids.Possible(first, bit)) {
                for (int i = first; i < end; ++i) {
                    auto& hit = At(i);
                    if (hit.Object == target) hit.Object = nullptr;
                }
            }
            first = end;
        }
    }
};
} // namespace YR::Display
