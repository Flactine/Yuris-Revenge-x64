// SPDX-License-Identifier: GPL-3.0-or-later
// Included in SimulationBridge. One host-owned slot per requested channel.
// No DLL address in the native observer banks. Never subscribe to the
// deterministic bank or grant an event token to a local observer.
namespace Local {
namespace N=YR::Common;
constexpr unsigned Priority=31;
struct Binding {
    uint32_t requested{},bound{};
    uint64_t generation{};
    YR_LocalCallbackV1 deliver{};
    void* context{};
    bool busy{};
} active;
static_assert(sizeof(YR_LocalNoticeV1)==88 && sizeof(YR_LocalEventsV1)==24);

void Send(const YR_LocalNoticeV1& event) noexcept {
    if (!active.deliver || active.busy) return;
    active.busy=true;
    active.deliver(active.context,&event);
    active.busy=false;
}
uint32_t Reason(const N::ObjectNotice& n) noexcept {
    switch (n.world) {
        case N::WorldReason::Placement: return YR_REASON_PLACED;
        case N::WorldReason::Boarding: return YR_REASON_BOARDED;
        case N::WorldReason::Unload: return YR_REASON_UNLOADED;
        case N::WorldReason::Withdrawal: return YR_REASON_WITHDRAWN;
        case N::WorldReason::Removal: return YR_REASON_REMOVED;
        default: break;
    }
    switch (n.reason) {
        case N::RemovalReason::FactoryAbandoned: return YR_REASON_ABANDONED;
        case N::RemovalReason::Sold: return YR_REASON_SOLD;
        case N::RemovalReason::Unspecified: return YR_REASON_REMOVED;
        default: break;
    }
    switch (n.ownership) {
        case N::OwnerReason::Capture: return YR_REASON_CAPTURED;
        case N::OwnerReason::Control: return YR_REASON_CONTROL;
        case N::OwnerReason::Release: return YR_REASON_RELEASE;
        case N::OwnerReason::PermanentControl: return YR_REASON_PERMANENT;
        case N::OwnerReason::Dependent: return YR_REASON_DEPENDENT;
        default: return YR_REASON_NONE;
    }
}
void Object(const N::ObjectNotice& n) noexcept {
    if (!active.deliver || !OfflineSession() || active.generation!=n.subject.generation) return;
    const auto ref=TechnoRefs::Make(n.subject);
    if (!ref.registration) return;
    uint32_t kind;
    switch (n.event) {
        case N::ObjectEvent::Created: kind=YR_NOTICE_CREATED; break;
        case N::ObjectEvent::Removed: kind=YR_NOTICE_REMOVED; break;
        case N::ObjectEvent::EnteredWorld: kind=YR_NOTICE_ENTERED; break;
        case N::ObjectEvent::LeftWorld: kind=YR_NOTICE_LEFT; break;
        case N::ObjectEvent::OwnerChanged: kind=YR_NOTICE_OWNER_CHANGED; break;
        default: return;
    }
    Send({sizeof(YR_LocalNoticeV1),YR_NOTICE_OBJECT,kind,Reason(n),ref.generation,
          n.frame,n.type.id,n.ownerId,n.previousOwnerId,ref,n.position.X,n.position.Y,n.position.Z});
}
void MapEvent(const N::MapNotice& n) noexcept {
    if (!active.deliver || !OfflineSession() || active.generation!=n.state.generation) return;
    Send({sizeof(YR_LocalNoticeV1),YR_NOTICE_MAP,YR_NOTICE_MAP_EVENT,0,n.state.generation,
          n.state.frame,-1,-1,-1,{},0,0,0,n.event,n.actorId,n.superIndex});
}
void Bind(const N::ScenarioState& state) noexcept {
    if (!OfflineSession() || state.phase!=N::Phase::Running) return;
    active.generation=state.generation;
    const auto missing=active.requested & ~active.bound;
    if ((missing&YR_NOTICE_OBJECT) && N::ObserveObjects(Priority,Object)) active.bound|=YR_NOTICE_OBJECT;
    if ((missing&YR_NOTICE_MAP) && N::ObserveMap(Priority,MapEvent)) active.bound|=YR_NOTICE_MAP;
}
void Scenario(const N::ScenarioNotice& n) noexcept {
    if (!active.deliver) return;
    uint32_t event;
    switch (n.event) {
        case N::ScenarioEvent::Ready: event=YR_NOTICE_READY; break;
        case N::ScenarioEvent::Restored: event=YR_NOTICE_RESTORED; break;
        case N::ScenarioEvent::Clearing:
            // Engine::Retire already removed all per-scenario subscriptions.
            active.bound=YR_NOTICE_SESSION;
            if (!active.generation) return;
            active.generation=0;
            event=YR_NOTICE_CLEARING;
            break;
        case N::ScenarioEvent::LoadRejected: event=YR_NOTICE_REJECTED; break;
        case N::ScenarioEvent::RestoreFailed: event=YR_NOTICE_RESTORE_FAILED; break;
        default: return;
    }
    if (event!=YR_NOTICE_CLEARING && !OfflineSession()) return;
    const bool started=event==YR_NOTICE_READY || event==YR_NOTICE_RESTORED;
    if (started) Bind(n.state);
    Send({sizeof(YR_LocalNoticeV1),YR_NOTICE_SESSION,event,0,n.state.generation,n.state.frame});
    const auto missing=active.requested & ~active.bound;
    if (started && missing)
        Send({sizeof(YR_LocalNoticeV1),YR_NOTICE_SESSION,YR_NOTICE_UNAVAILABLE,missing,n.state.generation,n.state.frame});
}
} // namespace Local

bool WatchLocal(uint32_t channels,YR_LocalCallbackV1 deliver,void* context) noexcept {
    namespace N=YR::Common;
    auto& state=Local::active;
    if (!N::OnSimulationThread() || !context || state.busy || (channels&~7u) ||
        (state.context && state.context!=context)) return false;
    if (!channels) {
        // Clear borrowed addresses even when shutdown occurs after retirement.
        const auto prior=state.bound;
        state={};
        if (prior&YR_NOTICE_MAP) N::StopObservingMap(Local::Priority,Local::MapEvent);
        if (prior&YR_NOTICE_OBJECT) N::StopObservingObjects(Local::Priority,Local::Object);
        if (prior&YR_NOTICE_SESSION) N::StopObservingScenario(Local::Priority,Local::Scenario);
        return true;
    }
    if (!deliver || !(channels&YR_NOTICE_SESSION) || (state.requested&~channels)) return false;
    if (!state.deliver && !N::ObserveScenario(Local::Priority,Local::Scenario)) return false;
    const auto prior=state;
    state.requested=channels;
    state.bound|=YR_NOTICE_SESSION;
    state.deliver=deliver;
    state.context=context;
    Local::Bind(N::Scenario());
    if (state.generation && state.bound!=channels) {
        const auto added=state.bound & ~prior.bound;
        state=prior;
        if (added&YR_NOTICE_MAP) N::StopObservingMap(Local::Priority,Local::MapEvent);
        if (added&YR_NOTICE_OBJECT) N::StopObservingObjects(Local::Priority,Local::Object);
        if (added&YR_NOTICE_SESSION) N::StopObservingScenario(Local::Priority,Local::Scenario);
        return false;
    }
    return true;
}
