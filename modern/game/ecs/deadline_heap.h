// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace YR::ECS {
// A slot is embedded in a stable owner record and belongs to at most one
// deadline heap. Its rank comes from the native roster, never an address.
template<class Slot, bool Reverse = false>
class DeadlineHeap final {
    static constexpr auto absent = std::size_t(-1);
    std::vector<Slot*> timers;

    static bool Earlier(const Slot* a, const Slot* b) noexcept {
        return a->due != b->due ? a->due < b->due : (Reverse ? a->order > b->order : a->order < b->order);
    }
    void Exchange(std::size_t a, std::size_t b) noexcept {
        std::swap(timers[a],timers[b]);
        timers[a]->position = a;
        timers[b]->position = b;
    }
    // Only the changed root-to-leaf path can be out of order. A pause or
    // cancellation removes the existing entry, including a far future one.
    void Repair(std::size_t i) noexcept {
        if (i && Earlier(timers[i],timers[(i-1)/2])) {
            do {
                const auto parent = (i-1)/2;
                Exchange(i,parent);
                i = parent;
            } while (i && Earlier(timers[i],timers[(i-1)/2]));
            return;
        }
        while (i < timers.size()/2) {
            auto child = 2*i+1;
            if (child+1 < timers.size() && Earlier(timers[child+1],timers[child])) ++child;
            if (!Earlier(timers[child],timers[i])) break;
            Exchange(child,i);
            i = child;
        }
    }

public:
    void Clear() noexcept { timers.clear(); } // only when abandoning every owner
    void Remove(Slot& slot) noexcept {
        const auto i = slot.position;
        if (i == absent) return;
        timers[i] = timers.back();
        timers[i]->position = i;
        timers.pop_back();
        slot.position = absent;
        if (i < timers.size()) Repair(i);
    }
    void Set(Slot& slot, std::int64_t deadline) {
        if (slot.position == absent) {
            timers.push_back(&slot);
            slot.position = timers.size()-1;
        } else if (slot.due == deadline) return;
        slot.due = deadline;
        Repair(slot.position);
    }

    Slot* Due(std::int64_t now) noexcept {
        // On a frame jump, overdue owners compete in their normal native
        // order with those due now, not in the order of their stale clocks.
        while (!timers.empty()) {
            auto* first = timers.front();
            if (first->due > now) break;
            if (first->due == now) return first;
            first->due = now;
            Repair(0);
        }
        return nullptr;
    }
};
}
