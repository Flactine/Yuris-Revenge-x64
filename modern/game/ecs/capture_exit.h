// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_combat.h"
#include "game/ecs/callback_registration.h"

namespace YR::ECS {
// No handle survives the synchronous transfer. An unchanged index is the
// fast path. On churn, check the original registration before reading any
// native field, even if this address and ID were immediately reused.
class CaptureTurn final {
    const TechnoClass* const actor;
    const CallbackRegistration registration;
    const bool active, settled;
public:
    explicit CaptureTurn(const TechnoClass& object) :
        actor(&object), registration(object, TargetTracker),
        active(object.IsActive), settled(object.DestructionSettled) {}
    bool Same(const TechnoClass* object) const {
        return actor == object && registration.Current(TargetTracker);
    }
    bool Current(const HouseClass* owner) const {
        return registration.Current(TargetTracker) && (!active || actor->IsActive) &&
            (settled || !actor->DestructionSettled) && actor->House == owner;
    }
};

// A train can be rewired by the loss action of one of its cars. Only follow
// a given leader once on this synchronous path. Its own capture can still
// be superseded by a map action, including one targeting the same house.
class CaptureTrain final {
    inline static CaptureTrain* top{};
    CaptureTrain* const previous = top;
    const CaptureTurn& leader;
public:
    explicit CaptureTrain(const CaptureTurn& turn) : leader(turn) { top = this; }
    ~CaptureTrain() { top = previous; }
    CaptureTrain(const CaptureTrain&) = delete;
    CaptureTrain& operator=(const CaptureTrain&) = delete;
    static bool Visiting(const TechnoClass* object) {
        for (auto* p = top; p; p = p->previous)
            if (p->leader.Same(object)) return true;
        return false;
    }
};

// Capture removes activity before raising the loss trigger. A map action can
// synchronously capture or withdraw that same object while House is unchanged.
// Share one debit until a real re-entry. No state survives the call stack.
class CaptureExit final {
    inline static CaptureExit* top{};
    CaptureExit* const previous = top;
    const HouseClass* owner;
    const CaptureTurn turn;
    bool debited{};
    CaptureExit* const claim;

    // Only active nested capture calls can overlap. The usual event does
    // one null check. No object scan, heap allocation or retained game pointer.
    static CaptureExit* Find(const HouseClass* house, const TechnoClass* object) {
        for (auto* p = top; p; p = p->previous)
            if (p->owner == house && p->turn.Same(object)) return p;
        return nullptr;
    }
public:
    explicit CaptureExit(const TechnoClass& object) :
        owner(object.House), turn(object), claim(Find(owner, &object)) {
        if (!claim) top = this;
    }
    ~CaptureExit() { if (!claim) top = previous; }
    CaptureExit(const CaptureExit&) = delete;
    CaptureExit& operator=(const CaptureExit&) = delete;

    bool Current(const HouseClass* expected) const { return turn.Current(expected); }
    bool Debited() const { return claim ? claim->debited : debited; }
    // Between changing House and publishing active membership, a slave's
    // loss action can capture this actor again. Carry the outstanding debit
    // through that handoff. There is still no active entry to remove.
    void PendingArrival(const HouseClass* destination) {
        auto* p = claim ? claim : this;
        p->owner = destination;
        p->debited = true;
    }
    static bool Remove(const HouseClass* house, const TechnoClass* object) {
        auto* p = Find(house, object);
        if (!p) return true;
        if (p->debited) return false;
        p->debited = true;
        return true;
    }
    static void Add(const HouseClass* house, const TechnoClass* object) {
        if (auto* p = Find(house, object)) p->debited = false;
    }
};
}
