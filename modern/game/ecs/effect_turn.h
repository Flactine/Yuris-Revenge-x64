// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// Only the synchronous simulation call stack. Destruction and cancellation
// revoke outstanding borrows even when the allocator reuses an address.
// A nested particle delivery is legal. Advancing the same projectile or
// wave again inside its own impact, however, would deliver it twice.
// The optional tag keeps independent operations on one native class apart.
// For example, cancelling an order may interrupt a nested speed query.
template<class T, bool Exclusive = false, class Domain = void>
class EffectTurn final {
    inline static EffectTurn* current{};
    EffectTurn* const parent = current;
    const T* subject;
public:
    explicit EffectTurn(const T* value) : subject(value) {
        if constexpr (Exclusive) {
            for (auto* w = parent; w; w = w->parent) {
                if (w->subject == value) { subject = nullptr; break; }
            }
        }
        current = this;
    }
    ~EffectTurn() { current = parent; }
    EffectTurn(const EffectTurn&) = delete;
    EffectTurn& operator=(const EffectTurn&) = delete;
    bool Live() const { return subject != nullptr; }
    static void Clear() {
        for (auto* w = current; w; w = w->parent) w->subject = nullptr;
    }
    static void Retire(const T* value) {
        for (auto* w = current; w; w = w->parent)
            if (w->subject == value) w->subject = nullptr;
    }
};
}
