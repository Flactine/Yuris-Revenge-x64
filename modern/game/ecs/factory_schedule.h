// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include "deadline_heap.h"
#include <vector>

class FactoryClass;

namespace YR::ECS {
// An index over the native clocks. Neither an order nor its remaining
// production time is owned by the scheduler. Slots live in ProductionIndex
// records and survive a rehash. No pointer survives erasure or world reset.
class FactorySchedule final {
    static constexpr auto absent = std::size_t(-1);
    static constexpr auto waiting = (std::numeric_limits<std::int64_t>::max)();
public:
    struct Slot {
        FactoryClass* factory{};
        std::uint64_t order{};
        std::int64_t due{};
        std::size_t position = absent;
    };
    static constexpr int Sleep = -1;
    static constexpr int AwaitRuleOrPlacement = -2;

private:
    DeadlineHeap<Slot> timers;
    std::vector<Slot*> blocked;
    Slot* executing{};
    std::uint64_t cursor{};
    bool running{};
    bool interrupted{};

public:
    bool HasWaiters() const noexcept { return !blocked.empty(); }

    void Remove(Slot& slot) noexcept {
        if (executing == &slot) executing = nullptr;
        const auto i = slot.position;
        if (i == absent) return;
        if (slot.due != waiting) {
            timers.Remove(slot);
            return;
        }
        blocked[i] = blocked.back();
        blocked[i]->position = i;
        blocked.pop_back();
        slot.position = absent;
    }
    void Set(Slot& slot, int frame, int delay) {
        if (executing == &slot) executing = nullptr;
        if (delay == Sleep) {
            Remove(slot);
            return;
        }
        if (delay == AwaitRuleOrPlacement) {
            if (slot.position != absent && slot.due == waiting) return;
            Remove(slot);
            blocked.push_back(&slot);
            slot.due = waiting;
            slot.position = blocked.size()-1;
            return;
        }
        if (slot.due == waiting) Remove(slot);
        // A newly armed later lane still owns a turn in the current frame.
        // An already visited slot cannot charge twice, even after promotion.
        if (!delay && running && slot.order <= cursor) delay = 1;
        const auto deadline = std::int64_t(frame)+delay;
        timers.Set(slot, deadline);
    }

    // Configuration changes may turn a blocked foundation into an ordinary
    // order or a previously physical delivery into an automatic redemption.
    // Revisit only those waiters, once. Regular placement wakes one slot.
    void RulesChanged(int frame) {
        while (!blocked.empty()) Set(*blocked.back(),frame,0);
    }
    // Called together with destruction of the entire registration table.
    void Clear() noexcept {
        timers.Clear();
        blocked.clear();
        executing = nullptr;
        // A callback can also finish a rebuild before it returns. The new
        // roster owns its first pass, even if its frame number is smaller.
        cursor = 0;
        interrupted = running;
    }

    template<class Tick, class Next>
    int Run(int frame, Tick&& tick, Next&& next) {
        if (running || !timers.Due(frame)) return 0;
        running = true;
        interrupted = false;
        struct Finish {
            FactorySchedule& schedule;
            ~Finish() {
                schedule.executing = nullptr;
                schedule.cursor = 0;
                schedule.running = false;
            }
        } finish{*this};
        int count = 0;
        while (!interrupted) {
            auto* slot = timers.Due(frame);
            if (!slot) break;
            cursor = slot->order;
            executing = slot;
            ++count;
            tick(*slot);
            // The callback can destroy this order, its owner, or the world.
            // Set/Remove revoke the borrow, even on same-address reuse.
            if (executing) {
                const auto delay=next(*executing);
                // Sampling the next deadline can itself replace or park
                // this slot. Never overwrite that decision with the old one.
                if (executing) Set(*executing,frame,delay);
            }
        }
        return count;
    }
};
}
