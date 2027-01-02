// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/components.h"
#include "globals.h"

namespace YR::ECS {
// E1 shadow experiment only. The unit owns the deadline and points. Profile
// binding, offline checks and recovery remain in the original unit update.
template<bool Ordered> class ShieldTimers : private Components<int> {
    using Pool = Components<int>;
    bool Earlier(size_t i, size_t j) const noexcept {
        const auto& a = dense[i];
        const auto& b = dense[j];
        return a.value != b.value ? a.value < b.value : a.entity.id < b.entity.id;
    }

    // Repair just the changed path. Repeated damage never queues stale copies.
    void Repair(size_t i) noexcept {
        if constexpr (Ordered) {
            if (i >= Size()) return;
            if (i && Earlier(i, (i - 1) / 2)) {
                do {
                    const auto parent = (i - 1) / 2;
                    Exchange(i, parent);
                    i = parent;
                } while (i && Earlier(i, (i - 1) / 2));
                return;
            }
            while (i < Size() / 2) {
                auto child = 2 * i + 1;
                if (child + 1 < Size() && Earlier(child + 1, child)) ++child;
                if (!Earlier(child, i)) break;
                Exchange(i, child);
                i = child;
            }
        }
    }

    template<class Record> void Visit(size_t i, int frame, Record& record) const {
        if (i >= Size() || dense[i].value > frame) return;
        const auto& entry = dense[i];
        const auto* unit = Common::Resolve(entry.entity).object;
        if (unit && unit->ShieldDeadline() == entry.value && !unit->IsInLimbo && unit->Strength > 0)
            record(entry.entity);
        if constexpr (Ordered) {
            Visit(2 * i + 1, frame, record);
            Visit(2 * i + 2, frame, record);
        }
    }

public:
    using Pool::Size;
    using Pool::Clear;
    using Pool::Get;

    // Setup and swizzling do not publish creation notifications. Only at
    // Ready/Restored, seed the fresh index from the committed native roster.
    void Rebuild() {
        for (int i = 0; i < Technos.Count(); ++i) {
            const auto* u = Technos[i];
            if (u && u->ShieldDeadline() > 0 && !u->IsInLimbo && u->Strength > 0)
                Sync(Common::Reference(*u), *u);
        }
    }

    void Erase(Entity e) noexcept {
        const auto i = Position(e);
        if (i == Size()) return;
        RemoveAt(i);
        Repair(i);
    }

    void Sync(Entity e, const TechnoClass& unit) {
        if (Common::Resolve(e).object != &unit) return;
        if (unit.IsInLimbo || unit.Strength <= 0 || unit.ShieldDeadline() <= 0) {
            Erase(e);
            return;
        }
        Repair(StoreResolved(e, unit.ShieldDeadline()));
    }

    // Record candidates only. No mutation in callbacks, no simulation in heap
    // order. Overdue offline timers stay eligible until the native tick heals.
    template<class Record> void VisitDue(int frame, Record&& record) const {
        if constexpr (Ordered) {
            Visit(0, frame, record);
        } else {
            // Compact-list control for the benchmark, visits active timers only.
            for (size_t i = 0; i < Size(); ++i) Visit(i, frame, record);
        }
    }
};
using ShieldDeadlines = ShieldTimers<true>;
} // namespace YR::ECS
