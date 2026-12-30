// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_lifetime.h"
#include "game/passenger_limbo.h"

// Engine entry points only. Loading restores the tracker directly and must
// never issue a creation notice for an object awaiting pointer swizzling.
namespace YR::Common::Engine {
// Only the product being abandoned is marked. Other objects may be deleted
// synchronously by its destructor, including another factory's product.
inline const TechnoClass* abandoned{};
class AbandonScope {
    const TechnoClass* prior = abandoned;
public:
    explicit AbandonScope(const TechnoClass* product) noexcept { abandoned = product; }
    AbandonScope(const AbandonScope&) = delete;
    ~AbandonScope() { abandoned = prior; }
};

inline bool Observed(const TechnoClass& object) noexcept {
    return !Detail::objects.Empty() && Detail::phase == Phase::Running && object.Fetch_ID() > 0;
}

// Delete_Me queues destruction. Keep the sale with this registration until
// the destructor runs, even if the sale scope has already returned.
inline void Sold(const TechnoClass& object) {
    const auto* node = TargetTracker.Find_Index(object.Fetch_ID());
    if (node && node->Data == &object) node->Sold = true;
}

inline ObjectNotice Snapshot(const TechnoClass& object, ObjectEvent event, TechnoRef ref) {
    const auto* type = object.Techno_Type_Class();
    return {event, ref, ::Frame,
        type ? TypeKey::From(*type) : TypeKey{RTTI_NONE, -1},
        object.House ? object.House->Fetch_ID() : -1,
        event != ObjectEvent::Removed ? RemovalReason::None :
            abandoned == &object ? RemovalReason::FactoryAbandoned : RemovalReason::Unspecified, object.Position};
}

inline void Created(const TechnoClass& object, bool registered) {
    if (!registered || !Observed(object)) return;
    const auto ref = Reference(object);
    if (ref.registration) Detail::objects.Publish(Snapshot(object, ObjectEvent::Created, ref));
}

// Control managers and dependent transfers publish after their links settle.
// Before entering native capture, wrappers for that object share one notice.
// A transfer triggered *inside* capture can succeed while its caller aborts.
class OwnerTransfer {
    inline static OwnerTransfer* pending{};
    OwnerTransfer* prior{};
    TechnoRef subject{};
    int oldId = -1;
    int expectedId = -1;
    OwnerReason reason;
    bool entered{};
    bool superseded{};

    bool Same(TechnoRef ref) const noexcept {
        return subject.generation == ref.generation && subject.registration == ref.registration &&
            subject.id == ref.id && subject.kind == ref.kind;
    }
public:
    OwnerTransfer(const TechnoClass& object, const HouseClass* next, OwnerReason cause = OwnerReason::Capture)
        : reason(cause) {
        if (!Observed(object) || !next || !object.House || object.House == next) return;
        const auto ref = Reference(object);
        if (!ref.registration || (pending && !pending->entered && pending->Same(ref))) return;
        subject = ref;
        oldId = object.House->Fetch_ID();
        expectedId = next->Fetch_ID();
        prior = pending;
        pending = this;
    }
    OwnerTransfer(const OwnerTransfer&) = delete;
    OwnerTransfer& operator=(const OwnerTransfer&) = delete;
    ~OwnerTransfer() { if (subject.generation) pending = prior; }

    static void EnterCapture(const TechnoClass& object) noexcept {
        if (pending && pending->subject.id == object.Fetch_ID()) pending->entered = true;
    }

    void Commit() {
        if (!subject.generation) return;
        const auto ref = subject;
        subject = {};
        pending = prior;
        if (superseded || Detail::objects.Empty()) return;
        const auto* object = Resolve(ref).object;
        if (!object || !object->House || object->House->Fetch_ID() != expectedId || oldId == expectedId) return;
        // Only nested synchronous operations have parents. A map action on
        // another object can intervene, so the matching caller need not be
        // the immediate parent. A rejected transfer never consumes its notice.
        for (auto* outer = prior; outer; outer = outer->prior)
            if (outer->oldId == oldId && outer->Same(ref)) outer->superseded = true;
        auto notice = Snapshot(*object, ObjectEvent::OwnerChanged, ref);
        notice.previousOwnerId = oldId;
        notice.ownership = reason;
        Detail::objects.Publish(notice);
    }
};

// Boarding already has a scope shared with delayed credit handling.
// Unloading needs a separate marker when the carrier link is cleared first.
class UnloadScope {
    inline static const TechnoClass* current{};
    const TechnoClass* prior = current;
public:
    explicit UnloadScope(const TechnoClass* passenger) noexcept { current = passenger; }
    UnloadScope(const UnloadScope&) = delete;
    ~UnloadScope() { current = prior; }
    static bool Matches(const TechnoClass& object) noexcept { return current == &object; }
};

inline const TechnoClass* retiring{};

// Only the outer placement/removal path calls Commit, after its base
// operation succeeded. Never retain an object pointer across engine calls.
class WorldChange {
    std::optional<ObjectNotice> before;
public:
    WorldChange(const TechnoClass& object, ObjectEvent event) {
        if (!Observed(object) || retiring == &object) return;
        const bool entering = event == ObjectEvent::EnteredWorld;
        if (object.IsInLimbo != entering) return;
        const auto ref = Reference(object);
        if (!ref.registration) return;
        before = Snapshot(object, event, ref);
        before->world = entering ?
            (object.Transporter || object.IsInTransport || UnloadScope::Matches(object)
                ? WorldReason::Unload : WorldReason::Placement) :
            (YR::Game::PassengerLimbo::Boarding(&object) ? WorldReason::Boarding : WorldReason::Withdrawal);
    }
    void Commit() {
        if (!before || Detail::objects.Empty()) return;
        const auto* object = Resolve(before->subject).object;
        const bool entering = before->event == ObjectEvent::EnteredWorld;
        if (!object || object->IsInLimbo == entering) return;
        if (entering) {
            if (!object->IsActive) return;
            auto after = Snapshot(*object, before->event, before->subject);
            after.world = before->world;
            before.reset();
            Detail::objects.Publish(after);
        } else {
            const auto leave = *before;
            before.reset();
            Detail::objects.Publish(leave);
        }
    }
};

// Aircraft clears Class before unregistering. Capture values at destructor
// entry and publish only once the original tracker has removed the ID.
class Removal {
    const TechnoClass* subject;
    std::optional<ObjectNotice> notice;
    const TechnoClass* prior = retiring;
    bool inWorld = false;
public:
    explicit Removal(const TechnoClass& object) : subject(&object) {
        // Limbo may request a full detach too. The destructor scope, even
        // without subscribers, distinguishes it from permanent retirement.
        retiring = &object;
        if (!Observed(object)) return;
        const auto ref = Reference(object);
        if (!ref.registration) return;
        notice = Snapshot(object, ObjectEvent::Removed, ref);
        inWorld = !object.IsInLimbo;
    }
    Removal(const Removal&) = delete;
    ~Removal() { retiring = prior; }
    void Unregister(int id) const {
        const auto* node = TargetTracker.Find_Index(id);
        if (!node || node->Data != subject) return;
        if (notice && node->Registration != notice->subject.registration) return;
        const bool sold = node->Sold;
        if (notice && inWorld && Scenario().Accepts(notice->subject.generation)) {
            auto leave = *notice;
            leave.event = ObjectEvent::LeftWorld;
            leave.reason = RemovalReason::None;
            leave.world = WorldReason::Removal;
            Detail::objects.Publish(leave);
            if (Resolve(notice->subject).object != subject) return;
        }
        if (TargetTracker.Remove_Index(id) && notice && Scenario().Accepts(notice->subject.generation)) {
            auto removed = *notice;
            if (sold) removed.reason = RemovalReason::Sold;
            Detail::objects.Publish(removed);
        }
    }
};

struct NoAction { void operator()() const noexcept {} };
template<class Finish = NoAction>
inline void RegisterNew(TechnoClass& object, Finish finish = {}) {
    if (NativeSave::constructingTechno) return;
    const bool registered = TargetTracker.Add_Index(object.Fetch_ID(), &object);
    finish();
    Created(object, registered);
}

// Nested Captured calls for dependents can update links even on failure.
// Publish only after the original caller's relationship has been restored.
template<class Relink = NoAction>
inline void CaptureDependent(TechnoClass& object, HouseClass* owner, bool announce, Relink relink = {}) {
    OwnerTransfer transfer(object, owner, OwnerReason::Dependent);
    const bool changed = object.Captured(owner, announce);
    relink();
    if (changed) transfer.Commit();
}

// Capture values before Spring can detach the source. Suppress stale notices
// if an action ends the scenario or replaces its observer set on reload.
class SuperActivation {
    int actor = -1;
    int index;
    std::uint64_t generation = 0;
public:
    SuperActivation(const HouseClass& owner, int superIndex) : index(superIndex) {
        if (Detail::mapEvents.Empty()) return;
        generation = Scenario().generation;
        actor = owner.Fetch_ID();
    }
    void Handled(int event) const {
        if (actor == -1 || Detail::mapEvents.Empty()) return;
        const auto state = Scenario();
        if (state.Accepts(generation)) Detail::mapEvents.Publish({event, actor, index, state});
    }
};
}
