// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/runtime/access.h"
#include <bit>
#include <type_traits>

namespace YR::Common::Detail {
template<class Notice, bool gameplay = false> class Observers {
    using Callback = Observer<Notice>;
    struct Slot { Callback callback{}; std::uint64_t revision{}; };
    // Separate priority banks prevent local observers from occupying or
    // cancelling deterministic subscriptions. Simulation runs first.
    Slot slots[gameplay ? 64 : 32]{};
    std::uint64_t occupied{};
    std::uint64_t revision{};
    static bool MayChange(bool simulation) noexcept {
        if (simulation && !gameplay) return false;
        // A load started by input can install subscriptions during Ready/Restored.
        // Nested callbacks lose Setup. Rendering never has this permission.
        if (localAccess == Input && OnThread() && dispatch == Dispatch::Setup) return true;
        if (!WriteAccess()) return false;
        return (gameplay && !simulation) || dispatch != Dispatch::ReadOnly;
    }
public:
    bool Add(unsigned priority, Callback callback, bool simulation = false) noexcept {
        if (!MayChange(simulation) || !callback || priority >= 32) return false;
        if constexpr (gameplay) {
            if (phase != Phase::Running) return false;
        }
        const auto index = priority + (gameplay && !simulation ? 32 : 0);
        if (occupied & (1ull << index)) return false;
        slots[index] = {callback, ++revision};
        occupied |= 1ull << index;
        return true;
    }
    bool Remove(unsigned priority, Callback callback, bool simulation = false) noexcept {
        if (!MayChange(simulation) || !callback || priority >= 32) return false;
        const auto index = priority + (gameplay && !simulation ? 32 : 0);
        if (!(occupied & (1ull << index)) || slots[index].callback != callback) return false;
        occupied &= ~(1ull << index);
        return true;
    }
    void Clear() noexcept { occupied = 0; }
    bool Empty() const noexcept { return !occupied; }
    void Publish(const Notice& notice) const noexcept {
        if (!occupied) return;
        const auto outer = dispatch;
        // A local or setup callback cannot gain simulation privileges by
        // publishing another event. Only top-level startup can install hooks.
        auto access = Dispatch::ReadOnly;
        if constexpr (gameplay) {
            if (outer == Dispatch::None || outer == Dispatch::Simulation) access = Dispatch::Simulation;
        } else if constexpr (std::is_same_v<Notice, ScenarioNotice>) {
            if (outer == Dispatch::None && (notice.event == ScenarioEvent::Ready ||
                notice.event == ScenarioEvent::Restored)) access = Dispatch::Setup;
        }
        const auto cutoff = revision;
        // Only visit matching slots. Removal takes effect immediately,
        // including across nested calls. Replacements wait one dispatch.
        for (auto pending = occupied; pending; pending &= pending - 1) {
            const auto index = std::countr_zero(pending);
            const auto& slot = slots[index];
            if ((occupied & (1ull << index)) && slot.revision <= cutoff) {
                dispatch = gameplay && index >= 32 ? Dispatch::ReadOnly : access;
                slot.callback(notice);
            }
        }
        dispatch = outer;
    }
};
}
