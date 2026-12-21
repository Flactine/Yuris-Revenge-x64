// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_object.h"
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace YR::ECS {
// Process-local handles. No raw object pointers, serialized IDs or new ID allocator.
using Entity = Common::TechnoRef;

inline bool Same(Entity a, Entity b) noexcept {
    return a.id == b.id && a.generation == b.generation &&
        a.registration == b.registration && a.kind == b.kind;
}

// Simulation thread only. Store derived values, never authoritative game state.
// Dense order is private to the index and must not determine simulation order.
template<class T> class Components {
    static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>);
protected:
    struct Entry { Entity entity; T value; };
    std::vector<Entry> dense;

private:
    // Tracker IDs may have large gaps. Allocate for occupied slots only.
    std::unordered_map<int, size_t> slots;

protected:
    size_t Position(Entity e) const noexcept {
        const auto it = slots.find(e.id);
        return it != slots.end() && Same(dense[it->second].entity, e) ? it->second : dense.size();
    }

    void Exchange(size_t i, size_t j) noexcept {
        std::swap(dense[i], dense[j]);
        slots.find(dense[i].entity.id)->second = i;
        slots.find(dense[j].entity.id)->second = j;
    }

    size_t Upsert(Entity e, T value) {
        if (!Common::Resolve(e).object) return dense.size();
        const auto [it, added] = slots.try_emplace(e.id, dense.size());
        if (added) {
            try {
                dense.push_back({e, value});
            } catch (...) {
                slots.erase(it);
                throw;
            }
        } else {
            // A new registration for this ID supersedes a missing removal.
            dense[it->second] = {e, value};
        }
        return it->second;
    }

public:
    size_t Size() const noexcept { return dense.size(); }
    void Clear() noexcept { slots.clear(); dense.clear(); }

    bool Set(Entity e, T value) {
        const auto i = Upsert(e, value);
        return i < dense.size();
    }

    // Borrowed until the next mutation. Revalidate even after silent tracker reuse.
    const T* Get(Entity e) const {
        const auto i = Position(e);
        return i < dense.size() && Common::Resolve(e).object ? &dense[i].value : nullptr;
    }

    // Removed can arrive after tracker teardown. Only the exact old handle may erase.
    bool Erase(Entity e) noexcept {
        const auto i = Position(e);
        if (i == dense.size()) return false;
        if (i + 1 != dense.size()) Exchange(i, dense.size() - 1);
        dense.pop_back();
        slots.erase(e.id);
        return true;
    }
};
} // namespace YR::ECS
