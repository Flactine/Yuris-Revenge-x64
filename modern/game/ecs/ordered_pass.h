// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class DiskLaserClass;
class TeamClass;
class TagClass;

namespace YR::ECS {
// A callback can nest a pass over the same list or a different house's
// list of the same type. Only the list identity and its unvisited range
// [next,end) survive a callback, never storage or a pending item.
template<class Domain>
class OrderedPass final {
    inline static thread_local OrderedPass* active = nullptr;
    OrderedPass* const outer = active;
    const void* const list;
    int next = 0;
    int end;

    OrderedPass(const void* owner, int count) : list(owner), end(count) { active = this; }
    ~OrderedPass() { active = outer; }
    OrderedPass(const OrderedPass&) = delete;
    OrderedPass& operator=(const OrderedPass&) = delete;
public:
    template<bool Reverse, class List, class Tick>
    static bool RunWhile(List& entries, Tick&& tick) {
        OrderedPass pass(&entries, entries.Count());
        while (pass.next < pass.end) {
            const int slot = Reverse ? --pass.end : pass.next++;
            auto* const entry = entries[slot];
            if (entry && !tick(*entry)) return false;
        }
        return true;
    }

    template<bool Reverse = false, class List, class Tick>
    static void Run(List& entries, Tick&& tick) {
        RunWhile<Reverse>(entries,[&](auto& entry) {
            tick(entry);
            return true;
        });
    }

    static void Truncated(const void* list, int count) {
        for (auto* pass = active; pass; pass = pass->outer) {
            if (list && pass->list != list) continue;
            if (pass->end > count) pass->end = count;
            if (pass->next > count) pass->next = count;
        }
    }

    static void Cleared(const void* list = nullptr) { Truncated(list, 0); }

    static void Prepended(const void* list) {
        for (auto* pass = active; pass; pass = pass->outer) {
            if (pass->list != list || pass->next == pass->end) continue;
            ++pass->next;
            ++pass->end;
        }
    }

    template<class List>
    static void Erased(const List& entries, int slot) {
        if (slot < 0) return;
        // Only active dispatch scopes, including an outer synchronous caller.
        for (auto* pass = active; pass; pass = pass->outer) {
            if (pass->list != &entries || slot >= pass->end) continue;
            --pass->end;
            if (slot < pass->next) --pass->next;
        }
    }

    // Plain logic/map lists have no edit hooks. A repeated tag must leave
    // every slot before deletion. Notify using the already compacted offset.
    template<class List>
    static void RemoveAll(List& entries, const Domain* target) {
        const int n = entries.Count();
        int kept = 0;
        for (int i = 0; i < n; ++i) {
            if (entries[i] == target) {
                Erased(entries, kept);
                continue;
            }
            if (i != kept) entries[kept] = entries[i];
            ++kept;
        }
        if (kept != n) entries.Set_Active(kept);
    }
};

using DiskPass = OrderedPass<DiskLaserClass>;
using TeamPass = OrderedPass<TeamClass>;
using TagPass = OrderedPass<TagClass>;
}
